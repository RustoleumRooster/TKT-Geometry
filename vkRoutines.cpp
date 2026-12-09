#include <irrlicht.h>
#include <cstring>
#include "LightMaps.h"
#include "vkModules.h"
#include "vkUtilModules.h"
#include "csg_classes.h"
#include "utils.h"
#include "geometry_scene.h"
#include "soa.h"
#include "vkSunlightModule.h"
#include "vkAreaLightModule.h"
#include "vkBouncedLightModule.h"
#include <vulkan/vulkan.h>
#include <cstdio>
#include <algorithm>

using namespace irr;
using namespace core;
using namespace std;

extern IrrlichtDevice* device;

//Edge correction and the image-layout transition modules are left implicit: each lighting
//module's edge_correction (expand_for_run adds the Lightmap_Edges_Module at bake time), and
//connect() bridging multi-image <-> image-array ports
void Vulkan_Workflow::make_default_workflow()
{
	clear();

	Create_Lightmap_Images_Module* create_images = new Create_Lightmap_Images_Module();
	//Create_Texture_Images_Module create_textures(&vulkan, configuration);
	AreaLight_Module* arealights = new AreaLight_Module();
	BouncedLight_Module* bouncedLight = new BouncedLight_Module();
	BouncedLight_Module* bouncedLight2 = new BouncedLight_Module();
	Download_Textures_Module* download_textures = new Download_Textures_Module();
	//Download_TextureArray_Module* download_textures = (Download_TextureArray_Module*)vulkan.create_module<Download_TextureArray_Module>();
	Merge_Images_Module* merge_images = new Merge_Images_Module();
	Merge_Images_Module* merge_images2 = new Merge_Images_Module();

	//Sunlight gets its own images: AreaLight and Sunlight both write in place, and the
	//edge correction needs each one's g = 1 "written" markers before they're combined
	Create_Lightmap_Images_Module* create_images_sun = new Create_Lightmap_Images_Module();
	Sunlight_Module* sunlight = new Sunlight_Module();
	Merge_Images_Module* merge_direct = new Merge_Images_Module();

	download_textures->bFlip = true;

	//single triangle debugging: click a face, bake, then switch the 3D view to Triangles
	//	SUN_DEBUG_RAYS   - rays of the clicked texel
	//	SUN_DEBUG_TEXELS - texels the rasteriser visits for the clicked triangle
	sunlight->debug_mode.value = Sunlight_Module::SUN_DEBUG_OFF;

	add(create_images);
	add(arealights);
	add(bouncedLight);
	add(bouncedLight2);
	add(download_textures);
	add(merge_images);
	add(merge_images2);

	add(create_images_sun);
	add(sunlight);
	add(merge_direct);

	//==========================================
	// Direct light: area lights + sunlight
	//
	//	create_images     -> arealights --\
	//	                                    merge_direct -> (direct)
	//	create_images_sun -> sunlight   --/
	//
	// merge_direct adds images_in_0 into images_in_1 in place, so the direct light
	// lives in the sunlight's images from here on
	//

	connect(&create_images->images_out, &arealights->images_in);
	connect(&create_images_sun->images_out, &sunlight->images_in);

	connect(&arealights->images_out, &merge_direct->images_in_0);
	connect(&sunlight->images_out, &merge_direct->images_in_1);

	//==========================================
	// Bounced light, from the combined direct light
	//

	connect(&merge_direct->images_out, &bouncedLight->images_in);
	connect(&bouncedLight->images_out, &bouncedLight2->images_in);

	connect(&bouncedLight->images_out, &merge_images->images_in_0);
	connect(&bouncedLight2->images_out, &merge_images->images_in_1);

	//final = direct + (bounce 1 + bounce 2)
	connect(&merge_direct->images_out, &merge_images2->images_in_0);
	connect(&merge_images->images_out, &merge_images2->images_in_1);

	connect(&merge_images2->images_out, &download_textures->images_in);

	texture_module = download_textures;
}

void Vulkan_Workflow::initialize_and_run(Vulkan_App* vulkan)
{
	for (Vulkan_Module* mod : items)
	{
		mod->initialize(vulkan);
	}

	bind_system_ports(vulkan->geo_module);

	vulkan->run_workflow();
	vulkan->cleanup();
}

void Vulkan_Workflow::bind_system_ports(Geometry_Module* geo)
{
	if (!geo)
		return;

	for (Vulkan_Module* mod : items)
	{
		reflect::TypeDescriptor_Struct* tD = mod->GetDynamicReflection();

		for (reflect::Member& m : tD->members)
		{
			if (!(m.flags & FLAG_SYSTEM_PORT) || !reflect::is_input_member(m))
				continue;

			reflect::input_type* in = (reflect::input_type*)m.get(mod);
			if (in->is_connected())
				continue;

			reflect::output_type* out = geo->get_output_by_name(m.name);
			if (!out || !reflect::connect_ports(out, in))
				cout << tD->name << "::" << m.name << ": no matching geometry output\n";
		}
	}
}

const char* Vulkan_Workflow::file_magic() const
{
	static const char magic[8] = { 'T','K','T','V','K','W','F','\0' };
	return magic;
}

void Vulkan_Workflow::expand_for_run()
{
	//collected first: inserting adds to items
	std::vector<Lighting_Module*> lights;
	for (Vulkan_Module* mod : items)
	{
		Lighting_Module* light = dynamic_cast<Lighting_Module*>(mod);
		if (light && light->edge_correction)
			lights.push_back(light);
	}

	for (Lighting_Module* light : lights)
	{
		reflect::output_type* out = light->get_output_by_name("images_out");

		//nothing downstream: the correction would go nowhere
		std::vector<reflect::input_type*> dests;
		downstream_inputs(out, dests);
		if (dests.empty())
			continue;

		if (!insert_after(out, new Lightmap_Edges_Module()))
			cout << light->GetDynamicReflection()->name << ": could not add edge correction\n";
	}
}

void Vulkan_Workflow::onLoaded(u32 version)
{
	//before version 2, edge correction was a module in the graph. Each one becomes its
	//lighting module's edge_correction setting (which v1 files don't have, so it loaded as
	//true), and is spliced out
	if (version < 2)
	{
		std::vector<Lighting_Module*> lights;
		std::vector<Lightmap_Edges_Module*> old_edges;

		for (Vulkan_Module* mod : items)
		{
			if (Lighting_Module* light = dynamic_cast<Lighting_Module*>(mod))
				lights.push_back(light);
			else if (Lightmap_Edges_Module* e = dynamic_cast<Lightmap_Edges_Module*>(mod))
				old_edges.push_back(e);
		}

		for (Lighting_Module* light : lights)
			light->edge_correction = false;

		for (Lightmap_Edges_Module* e : old_edges)
		{
			reflect::output_type* src = upstream_output(&e->images_in);
			Lighting_Module* light = src ? dynamic_cast<Lighting_Module*>(static_cast<Vulkan_Module*>(src->owner)) : NULL;

			if (light)
				light->edge_correction = true;
			else
				cout << "workflow upgrade: dropped an Edge Correction module that didn't follow a lighting module\n";

			splice_out(e);
		}

		//the saved arrangement has holes where the Edge Correction modules were. Clearing
		//every position makes the graph view lay the graph out again (auto_layout_modules
		//only runs when no visible module has a position)
		if (!old_edges.empty())
		{
			for (Vulkan_Module* mod : items)
			{
				mod->pos.X = 0;
				mod->pos.Y = 0;
			}
		}
	}

	texture_module = NULL;
	for (Vulkan_Module* mod : items)
	{
		if (!texture_module)
			texture_module = dynamic_cast<Download_Textures_Module*>(mod);
	}
}

//================================================================
// geometry_scene lightmap workflow
//

Vulkan_Workflow* geometry_scene::get_lightmap_workflow()
{
	if (!lightmap_workflow)
	{
		lightmap_workflow = new Vulkan_Workflow();
		lightmap_workflow->make_default_workflow();
	}
	return lightmap_workflow;
}

bool geometry_scene::save_lightmap_workflow(const std::string& fname)
{
	return get_lightmap_workflow()->save(fname);
}

bool geometry_scene::load_lightmap_workflow(const std::string& fname)
{
	Vulkan_Workflow* wf = new Vulkan_Workflow();

	if (!wf->load(fname))
	{
		delete wf;
		return false;
	}

	free_lightmap_workflow();
	lightmap_workflow = wf;
	return true;
}

void geometry_scene::free_lightmap_workflow()
{
	if (lightmap_workflow)
		delete lightmap_workflow;
	lightmap_workflow = NULL;
}

//================================================================
// Graph policy: transition modules
//
// A multi-image output can feed an image-array input (and back) through a hidden
// transition module; tkt_graph::connect adds it and disconnect / remove_node clean it up.
//

static bool is_image_bridge(const reflect::TypeDescriptor_Struct* from, const reflect::TypeDescriptor_Struct* to)
{
	return (from == &vkMultiImageResource::Reflection && to == &vkImageArrayResource::Reflection)
		|| (from == &vkImageArrayResource::Reflection && to == &vkMultiImageResource::Reflection);
}

bool Vulkan_Workflow::can_bridge(reflect::output_type* out, reflect::input_type* in) const
{
	return is_image_bridge(out->port_type(), in->port_type());
}

Vulkan_Module* Vulkan_Workflow::make_transition_node(reflect::output_type* out, reflect::input_type* in)
{
	const reflect::TypeDescriptor_Struct* from = out->port_type();
	const reflect::TypeDescriptor_Struct* to = in->port_type();

	if (from == &vkMultiImageResource::Reflection && to == &vkImageArrayResource::Reflection)
		return new MultiImage_To_ImageArray_Module();

	if (from == &vkImageArrayResource::Reflection && to == &vkMultiImageResource::Reflection)
		return new ImageArray_To_MultiImage_Module();

	return NULL;
}

void Vulkan_Workflow::onItemRemoved(Vulkan_Module* mod)
{
	tkt_graph<Vulkan_Module>::onItemRemoved(mod);

	if (mod == texture_module)
		texture_module = NULL;
}

void Lightmap_Routine(geometry_scene* g_scene, Lightmap_Configuration* configuration, std::vector<irr::video::ITexture*>& textures, Lightmap_Configuration* configuration1)
{
	//==================================
	// Setup 
	//

	Geometry_Assets geo_assets(g_scene, configuration);

	Vulkan_App vulkan(&geo_assets,configuration, device->getVideoDriver());

	//run a copy of the scene's workflow: running changes module/input state, and the
	//scene's copy is also what the editor graph view displays
	Vulkan_Workflow* workflow = new Vulkan_Workflow();

	if (!workflow->clone_from(g_scene->get_lightmap_workflow()) || !workflow->texture_module)
	{
		cout << "could not copy the scene's lightmap workflow, using the default\n";
		delete workflow;
		workflow = new Vulkan_Workflow();
		workflow->make_default_workflow();
	}

	//bFlip isn't serialized (module member lists are assumed to hold only inputs/outputs),
	//so restore what make_default_workflow sets
	workflow->texture_module->bFlip = true;

	//edge correction etc. are implicit in the edited graph
	workflow->expand_for_run();

	workflow->initialize_and_run(&vulkan);

	//debug lines from the modules, drawn by the 3D panel in Triangles view
	if (geo_assets.debug_graph.lines.size() > 0 || geo_assets.debug_graph.points.size() > 0)
	{
		g_scene->special_graph.lines = geo_assets.debug_graph.lines;
		g_scene->special_graph.points = geo_assets.debug_graph.points;
	}

	textures = workflow->texture_module->textures;
	delete workflow;
}
