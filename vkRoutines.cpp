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

void Vulkan_Workflow::make_default_workflow()
{
	clear();

	Create_Lightmap_Images_Module* create_images = new Create_Lightmap_Images_Module();
	//Create_Texture_Images_Module create_textures(&vulkan, configuration);
	AreaLight_Module* arealights = new AreaLight_Module();
	Lightmap_Edges_Module* edges = new Lightmap_Edges_Module();
	Lightmap_Edges_Module* edges2 = new Lightmap_Edges_Module();
	Lightmap_Edges_Module* edges3 = new Lightmap_Edges_Module();
	//MultiImage_To_ImageArray_Module* map_images_as_array = (MultiImage_To_ImageArray_Module*)vulkan.create_module<MultiImage_To_ImageArray_Module>();
	//ImageArray_To_MultiImage_Module* map_array_as_images = (ImageArray_To_MultiImage_Module*)vulkan.create_module<ImageArray_To_MultiImage_Module>();
	MultiImage_Copy_Module* copy_images = new MultiImage_Copy_Module();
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
	Lightmap_Edges_Module* edges_sun = new Lightmap_Edges_Module();
	Merge_Images_Module* merge_direct = new Merge_Images_Module();

	download_textures->bFlip = true;

	//single triangle debugging: click a face, bake, then switch the 3D view to Triangles
	//	SUN_DEBUG_RAYS   - rays of the clicked texel
	//	SUN_DEBUG_TEXELS - texels the rasteriser visits for the clicked triangle
	sunlight->debug_mode.value = Sunlight_Module::SUN_DEBUG_OFF;

	ImageArray_To_MultiImage_Module* link0 = new ImageArray_To_MultiImage_Module();
	MultiImage_To_ImageArray_Module* link1 = new MultiImage_To_ImageArray_Module();
	ImageArray_To_MultiImage_Module* link2 = new ImageArray_To_MultiImage_Module();
	MultiImage_To_ImageArray_Module* link3 = new MultiImage_To_ImageArray_Module();

	
	add(create_images);
	add(arealights);
	add(edges);
	add(edges2);
	add(edges3);
	add(copy_images);
	add(bouncedLight);
	add(bouncedLight2);
	add(download_textures);
	add(merge_images);
	add(merge_images2);

	add(link0);
	add(link1);
	add(link2);
	add(link3);

	add(create_images_sun);
	add(sunlight);
	add(edges_sun);
	add(merge_direct);

	//==========================================
	// Direct light: area lights + sunlight
	//
	//	create_images     -> arealights -> edges     --\
	//	                                                 merge_direct -> (direct)
	//	create_images_sun -> sunlight   -> edges_sun --/
	//
	// merge_direct adds images_in_0 into images_in_1 in place, so the direct light
	// lives in edges_sun's images from here on
	//

	reflect::connect(&create_images->images_out, &arealights->images_in);
	reflect::connect(&arealights->images_out, &edges->images_in);

	reflect::connect(&create_images_sun->images_out, &sunlight->images_in);
	reflect::connect(&sunlight->images_out, &edges_sun->images_in);

	reflect::connect(&edges->images_out, &merge_direct->images_in_0);
	reflect::connect(&edges_sun->images_out, &merge_direct->images_in_1);

	//==========================================
	// Bounced light, from the combined direct light
	//

	reflect::connect(&merge_direct->images_out, &link1->images_in);
	reflect::connect(&link1->images_out, &bouncedLight->images_in);

	reflect::connect(&bouncedLight->images_out, &link2->images_in);
	reflect::connect(&link2->images_out, &edges2->images_in);

	reflect::connect(&edges2->images_out, &link3->images_in);
	reflect::connect(&link3->images_out, &bouncedLight2->images_in);

	reflect::connect(&bouncedLight2->images_out, &link0->images_in);
	reflect::connect(&link0->images_out, &edges3->images_in);


	reflect::connect(&edges2->images_out, &merge_images->images_in_0);
	reflect::connect(&edges3->images_out, &merge_images->images_in_1);

	//final = direct + (bounce 1 + bounce 2)
	reflect::connect(&merge_direct->images_out, &merge_images2->images_in_0);
	reflect::connect(&merge_images->images_out, &merge_images2->images_in_1);

	reflect::connect(&merge_images2->images_out, &download_textures->images_in);

	texture_module = download_textures;
}

void Vulkan_Workflow::initialize_and_run(Vulkan_App* vulkan)
{
	for (Vulkan_Module* mod : items)
	{
		mod->initialize(vulkan);
	}

	vulkan->run_workflow();
	vulkan->cleanup();
}

//Workflow files start with a magic + version. Files from before the header start straight
//with the module count (a small size_t), which can't match the magic.
//	version 1: module settings blocks (TypeDescriptor_VkMod_Struct::serialize)
static const char workflow_file_magic[8] = { 'T','K','T','V','K','W','F','\0' };
static const u32 workflow_file_version = 1;

bool Vulkan_Workflow::save(const std::string& fname)
{
	ofstream wf(fname, ios::out | ios::binary);

	if (!wf)
	{
		cout << "Cannot open file " << fname << "\n";
		return false;
	}

	wf.write(workflow_file_magic, sizeof(workflow_file_magic));
	wf.write((char*)&workflow_file_version, sizeof(u32));

	reflect::TypeDescriptor_Struct* tD = &Vulkan_Workflow::Reflection;
	//tD->dump(this, 0);
	tD->serialize(wf, this);

	return wf.good();
}

bool Vulkan_Workflow::load(const std::string& fname)
{
	ifstream rf(fname, ios::in | ios::binary);

	if (!rf)
	{
		cout << "Cannot open file " << fname << "\n";
		return false;
	}

	u32 version = 0;
	{
		char magic[sizeof(workflow_file_magic)] = {};
		rf.read(magic, sizeof(magic));

		if (rf && memcmp(magic, workflow_file_magic, sizeof(magic)) == 0)
			rf.read((char*)&version, sizeof(u32));
		else
		{
			rf.clear();
			rf.seekg(0);
		}
	}

	if (version > workflow_file_version)
	{
		cout << fname << ": workflow file version " << version << " is newer than this editor reads ("
			<< workflow_file_version << ")\n";
		return false;
	}

	//deserializing resizes items over the existing pointers, so free those first
	clear();

	reflect::TypeDescriptor_Struct* tD = &Vulkan_Workflow::Reflection;
	reflect::TypeDescriptor_VkMod_Struct::load_version = version;
	tD->deserialize(rf, this);
	reflect::TypeDescriptor_VkMod_Struct::load_version = workflow_file_version;
	//tD->dump(this, 0);

	texture_module = NULL;
	for (Vulkan_Module* mod : items)
	{
		if (!texture_module)
			texture_module = dynamic_cast<Download_Textures_Module*>(mod);
	}

	return true;
}

bool Vulkan_Workflow::clone_from(Vulkan_Workflow* src)
{
	//round trip through the serializer, which only takes file streams
	const char* tmp_name = "lm_workflow_clone.tmp";

	if (!src || !src->save(tmp_name))
		return false;

	bool ok = load(tmp_name);
	std::remove(tmp_name);
	return ok;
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
// Editing connections
//

//calls f(input_type*) / g(output_type*) for each port of mod
template <typename IN_F, typename OUT_F>
static void for_each_port(Vulkan_Module* mod, IN_F f, OUT_F g)
{
	reflect::TypeDescriptor_Struct* tD = mod->GetDynamicReflection();
	for (reflect::Member& m : tD->members)
	{
		if (reflect::is_input_member(m))
			f((reflect::input_type*)m.get(mod));
		else if (reflect::is_output_member(m))
			g((reflect::output_type*)m.get(mod));
	}
}

bool Vulkan_Workflow::is_transition_module(Vulkan_Module* mod)
{
	if (!mod)
		return false;
	reflect::TypeDescriptor_VkMod_Struct* tD = (reflect::TypeDescriptor_VkMod_Struct*)mod->GetDynamicReflection();
	return (tD->flags & REFLECT_VKMOD_FLAG_TRANSITION_MODULE) != 0;
}

bool Vulkan_Workflow::contains(Vulkan_Module* mod) const
{
	if (!mod)
		return false;
	for (const VkMod_Reference& ref : items)
		if (ref.X == mod)
			return true;
	return false;
}

//true if to is from, or is downstream of it
static bool reaches(Vulkan_Module* from, Vulkan_Module* to)
{
	std::vector<Vulkan_Module*> stack{ from };
	std::vector<Vulkan_Module*> visited;

	while (!stack.empty())
	{
		Vulkan_Module* mod = stack.back();
		stack.pop_back();

		if (mod == to)
			return true;
		if (std::find(visited.begin(), visited.end(), mod) != visited.end())
			continue;
		visited.push_back(mod);

		for_each_port(mod,
			[](reflect::input_type*) {},
			[&](reflect::output_type* out) {
				for (reflect::input_type* in : out->dest_inputs)
					if (in->owner)
						stack.push_back(in->owner);
			});
	}
	return false;
}

//the transition module type that turns out's resource into in's, or NULL
static Vulkan_Module* make_transition_module(reflect::output_type* out, reflect::input_type* in)
{
	const reflect::TypeDescriptor_Struct* from = out->resource_type();
	const reflect::TypeDescriptor_Struct* to = in->resource_type();

	if (from == &vkMultiImageResource::Reflection && to == &vkImageArrayResource::Reflection)
		return new MultiImage_To_ImageArray_Module();

	if (from == &vkImageArrayResource::Reflection && to == &vkMultiImageResource::Reflection)
		return new ImageArray_To_MultiImage_Module();

	return NULL;
}

static bool can_bridge(reflect::output_type* out, reflect::input_type* in)
{
	const reflect::TypeDescriptor_Struct* from = out->resource_type();
	const reflect::TypeDescriptor_Struct* to = in->resource_type();

	return (from == &vkMultiImageResource::Reflection && to == &vkImageArrayResource::Reflection)
		|| (from == &vkImageArrayResource::Reflection && to == &vkMultiImageResource::Reflection);
}

const char* Vulkan_Workflow::check_connection(reflect::output_type* out, reflect::input_type* in)
{
	if (!out || !in)
		return "missing port";

	if (!contains(out->owner) || !contains(in->owner))
		return "module is not in this workflow";

	if (out->owner == in->owner)
		return "can't connect a module to itself";

	if (!out->resource_type() || !in->resource_type())
		return "port has no resource type";

	if (out->resource_type() != in->resource_type() && !can_bridge(out, in))
		return "port types don't match";

	//in's module is upstream of out's: out -> in would close a loop, and none of it would run
	if (reaches(in->owner, out->owner))
		return "connection would make a cycle";

	return NULL;
}

bool Vulkan_Workflow::connect(reflect::output_type* out, reflect::input_type* in)
{
	if (const char* reason = check_connection(out, in))
	{
		cout << "can't connect: " << reason << "\n";
		return false;
	}

	if (in->src_output == out)
		return true;

	//drop the old source through disconnect() so a transition module it used goes too
	disconnect(in);

	if (out->resource_type() == in->resource_type())
		return reflect::connect_ports(out, in);

	Vulkan_Module* link = make_transition_module(out, in);
	if (!link)
		return false;

	add(link);

	reflect::TypeDescriptor_VkMod_Struct* tD = (reflect::TypeDescriptor_VkMod_Struct*)link->GetDynamicReflection();
	reflect::input_type* link_in = tD->get_input0(link);
	reflect::output_type* link_out = tD->get_output0(link);

	if (!reflect::connect_ports(out, link_in) || !reflect::connect_ports(link_out, in))
	{
		cout << "can't connect: transition module didn't fit\n";
		remove(link); //onItemRemoved disconnects whatever did connect
		return false;
	}

	return true;
}

void Vulkan_Workflow::disconnect(reflect::input_type* in)
{
	if (!in || !in->src_output)
		return;

	Vulkan_Module* src = in->src_output->owner;
	reflect::output_type* src_out = in->src_output;

	reflect::disconnect_port(in);

	//a transition module feeding nothing has no purpose
	if (is_transition_module(src) && src_out->dest_inputs.empty() && contains(src))
		remove(src);
}

void Vulkan_Workflow::disconnect_output(reflect::output_type* out)
{
	if (!out)
		return;

	//copy: disconnecting edits dest_inputs
	std::vector<reflect::input_type*> dests = out->dest_inputs;

	for (reflect::input_type* in : dests)
	{
		if (is_transition_module(in->owner) && contains(in->owner))
			remove(in->owner); //onItemRemoved disconnects both of its sides
		else
			reflect::disconnect_port(in);
	}
}

void Vulkan_Workflow::disconnect_all(Vulkan_Module* mod)
{
	if (!mod)
		return;

	for_each_port(mod,
		[](reflect::input_type* in) { reflect::disconnect_port(in); },
		[](reflect::output_type* out) { reflect::disconnect_output(out); });
}

bool Vulkan_Workflow::remove_module(Vulkan_Module* mod)
{
	if (!contains(mod))
		return false;

	//transition modules next to mod: they only exist to bridge to / from it
	std::vector<Vulkan_Module*> links;
	for_each_port(mod,
		[&](reflect::input_type* in) {
			if (in->src_output && is_transition_module(in->src_output->owner))
				links.push_back(in->src_output->owner);
		},
		[&](reflect::output_type* out) {
			for (reflect::input_type* in : out->dest_inputs)
				if (is_transition_module(in->owner))
					links.push_back(in->owner);
		});

	remove(mod); //onItemRemoved disconnects it

	//removed one at a time, after mod: remove() can't be re-entered from onItemRemoved.
	//A link that still has both sides connected bridges something else, so it stays
	for (Vulkan_Module* link : links)
	{
		if (!contains(link))
			continue;

		reflect::TypeDescriptor_VkMod_Struct* tD = (reflect::TypeDescriptor_VkMod_Struct*)link->GetDynamicReflection();
		reflect::input_type* link_in = tD->get_input0(link);
		reflect::output_type* link_out = tD->get_output0(link);

		if (!link_in || !link_out || !link_in->src_output || link_out->dest_inputs.empty())
			remove(link);
	}

	return true;
}

//Only disconnects: removing other items from here would re-enter remove() / clear() while
//they iterate items (remove_module handles neighbouring transition modules)
void Vulkan_Workflow::onItemRemoved(Vulkan_Module* mod)
{
	disconnect_all(mod);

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