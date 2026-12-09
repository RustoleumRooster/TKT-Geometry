#pragma once

#ifndef _LIGHTMAP_MODULES_H_
#define _LIGHTMAP_MODULES_H_

#include <irrlicht.h>
#include <vector>
#include "BufferManager.h"
#include <iterator>
#include "vkDevice.h"
#include "vkModel.h"
#include "vk_BVH.h"
#include <vulkan/vulkan.h>
#include "vkDescriptors.h"
#include "vkBufferObject.h"
#include "vkComputePipeline.h"
#include "reflect_custom_types.h"
#include <fstream>
#include "tkt_graph.h"
#include "tkt_graph_presenter.h"
#include "tkt_reflection_factory.h"
#include "gpu_triangle_lists.h"


class GeometryStack;
class geometry_scene;
class MyDescriptorPool;
class Lightmap_Configuration;
class Download_Textures_Module;
class Vulkan_Module;

void Lightmap_Routine(geometry_scene*, Lightmap_Configuration*, std::vector<irr::video::ITexture*>&, Lightmap_Configuration*);


//================================================================
// The lightmap workflow: a tkt_graph (tkt_graph.h) of Vulkan_Modules.
//
// Ports are vk_input<TY> / vk_output<TY>, carrying a GPU resource TY. A
// workflow runs once, as dataflow: a module runs when all its inputs are
// ready, then hands its outputs on (vk_output::signal / push). Resources
// are destroyed once every consumer has used them (vkMemoryResource).
//

namespace reflect
{
	struct TypeDescriptor_VkMod_Struct : TypeDescriptor_GraphNode_Struct
	{
		TypeDescriptor_VkMod_Struct(void (*init)(TypeDescriptor_Struct*)); //registers with Vulkan_Module::factory
		Vulkan_Module* (*getNew)();
	};

	using TypeDescriptor_VkMod_Reference = TypeDescriptor_Typeless_Reference<Vulkan_Module>;

#define REFLECT_VKMOD() \
        virtual reflect::TypeDescriptor_Struct* GetDynamicReflection(); \
        friend struct reflect::DefaultResolver; \
        static reflect::TypeDescriptor_VkMod_Struct Reflection; \
        static void initReflection(reflect::TypeDescriptor_Struct*); \
		static Vulkan_Module* getNew();

#define REFLECT_VKMOD_BEGIN(type) \
        reflect::TypeDescriptor_VkMod_Struct type::Reflection{type::initReflection}; \
		Vulkan_Module* type::getNew(){ \
            return new type();\
            }\
        reflect::TypeDescriptor_Struct* type::GetDynamicReflection() {\
            return &type::Reflection;\
            }\
        void type::initReflection(reflect::TypeDescriptor_Struct* typeDesc) { \
            using T = type; \
            typeDesc->name = #type; \
            typeDesc->size = sizeof(T); \
            typeDesc->inherited_type = NULL; \
            typeDesc->name_func = NULL; \
            typeDesc->alias = typeDesc->name;\
			((reflect::TypeDescriptor_VkMod_Struct*)typeDesc)->getNew = type::getNew;


//Module settings use REFLECT_GRAPH_SETTING, module type flags REFLECT_GRAPH_FLAG (tkt_graph.h)

//name0 (an input) forwards its resource to name1 (an output): the module writes the resource
//in place and passes it on, so its consumers downstream of name1 keep it alive (vkMemoryResource)
#define REFLECT_STRUCT_MEMBER_FORWARD(name0,name1) \
		int a = offsetof(T,name0);int b = offsetof(T,name1);\
        for(int i=0;i<typeDesc->members.size();i++) {\
			if(strcmp(typeDesc->members[i].name,#name0)==0) {\
				for(int j=0;j<typeDesc->members.size();j++) {\
					if(strcmp(typeDesc->members[j].name,#name1)==0) { \
						typeDesc->members[i].forward_output = j; \
						std::cout << #name0 <<" FWD DST = "<<j<<", "<<typeDesc->members[j].name<<"\n";\
					}\
				}\
			}\
		}

#define REFLECT_VKMOD_END() \
		}

	//========================================================================================
	//  FACTORY CLASS
	//
	//

	using Vulkan_Reflection_Factory = ::tkt_reflection_factory<TypeDescriptor_VkMod_Struct>;
}

enum {
	RESOURCE_UNK,
	RESOURCE_VALID,
	RESOURCE_DESTROYED
};

struct vkMemoryResource
{
	vkMemoryResource(reflect::output_type*);
	void find_consumers(reflect::output_type*);
	void consume(reflect::input_type*);

	u32 reference_count = 0;
	std::vector<reflect::input_type*> consumers;
	virtual void destroy(VkDevice) = 0;
	reflect::output_type* owner = NULL;
	int status = RESOURCE_UNK;

	virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() = 0;
};

struct vkRaytraceResource
{
	
};

struct vkUniformBufferResource //: public vkMemoryResource
{

	VkBuffer Buffer;
	VkDeviceMemory BufferMemory;
	u32 range = 0;

	VkDescriptorSetLayoutBinding getDescriptorSetLayout(u32);
	VkDescriptorBufferInfo getDescriptorBufferInfo();

	void destroy(VkDevice);
	void writeToBuffer(VkDevice device, void* data, VkDeviceSize = VK_WHOLE_SIZE, VkDeviceSize offset = 0);

};

struct vkBufferResource : public vkMemoryResource
{
	VkBuffer Buffer;
	VkDeviceMemory BufferMemory;
	u32 range = 0;

	vkBufferResource(reflect::output_type* out) : vkMemoryResource(out) {}
	VkDescriptorSetLayoutBinding getDescriptorSetLayout(u32);
	VkDescriptorBufferInfo getDescriptorBufferInfo();

	void destroy(VkDevice);

	REFLECT3()
};

struct vkImageResource : public vkMemoryResource
{
	VkImage Image;
	VkDeviceMemory ImageMemory;
	VkImageView ImageView;

	vkImageResource(reflect::output_type* out) : vkMemoryResource(out) {}
	void destroy(VkDevice);
	void create_and_load_texture(MyDevice* device, video::IVideoDriver* driver, video::ITexture* tex);

	REFLECT3()
};

struct vkImageSubresource
{
	VkImage Image;
	VkDeviceMemory ImageMemory;
	VkImageView ImageView;

	void destroy(VkDevice);
	void create_and_load_texture(MyDevice* device, video::IVideoDriver* driver, video::ITexture* tex);

	REFLECT3()
};

struct vkImageArrayResource : public vkMemoryResource
{
	VkImage Image;
	VkDeviceMemory ImageMemory;
	VkImageView ImageView;

	int n_images = 0;

	vkImageArrayResource(reflect::output_type* out) : vkMemoryResource(out) {}

	void destroy(VkDevice);
	VkDescriptorSetLayoutBinding getDescriptorSetLayout(u32);
	VkDescriptorImageInfo* getDescriptorBufferInfo();
	void initializeDescriptorInfo();

	std::vector<VkDescriptorImageInfo> imageStorageInfo;

	REFLECT3()
};

struct vkMultiImageResource : public vkMemoryResource
{
	std::vector<vkImageSubresource> Images;

	vkMultiImageResource(reflect::output_type* out) : vkMemoryResource(out) {}

	VkDescriptorSetLayoutBinding getDescriptorSetLayout(u32);
	VkDescriptorImageInfo getDescriptorBufferInfo(u32);

	void destroy(VkDevice);

	REFLECT3()
};

class Vulkan_Module;

namespace reflect
{
	//==========================================
	// Vulkan dataflow ports
	//
	// Run state on top of the generic ports (tkt_graph.h). Only vk modules have these,
	// and their owner is always a Vulkan_Module.
	//

	struct vk_input_base : public input_type
	{
		//not reflected
		output_type* forward_output = NULL;	//REFLECT_STRUCT_MEMBER_FORWARD
		bool ready = false;					//the source module has run and handed over its resource

		Vulkan_Module* owner_module() const;
	};

	struct vk_output_base : public output_type
	{
		//not reflected
		bool ready = false;					//set by the module once its resource is valid

		virtual void consume(input_type*) = 0;
		virtual void signal() = 0;
		virtual void push() = 0;
	};

	template <typename TY>
	struct vk_input : public vk_input_base
	{
		vk_input() {}

		u64 old_uid;	//not reflected
		TY* X = NULL;			//not reflected

		virtual const reflect::TypeDescriptor_Struct* port_type() const override { return &TY::Reflection; }

		virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() { return &vk_input<TY>::Reflection; }
		REFLECT_CUSTOM_STRUCT()
	};

	template <typename TY>
	struct vk_output : public vk_output_base
	{
		vk_output() {}

		virtual void consume(input_type*);

		std::vector<u64> old_uids;	//not reflected
		TY* X = NULL;

		virtual void signal() override;
		virtual void push() override;

		virtual const reflect::TypeDescriptor_Struct* port_type() const override { return &TY::Reflection; }

		virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() { return &vk_output<TY>::Reflection; }
		REFLECT_CUSTOM_STRUCT()
	};

	//for building workflows in code; the editor goes through Vulkan_Workflow::connect
	template <typename TY>
	void connect(vk_output<TY>* out, vk_input<TY>* in)
	{
		connect_ports(out, in);
	}

	template <typename TY>
	void vk_output<TY>::consume(input_type* in)
	{
		X->consume(in);
	}

	//hand X to every connected input; signal() also lets each destination module run.
	//dest_inputs holds the live connections (input owners are set by set_ptrs), so no uid lookup
	template <typename TY>
	void vk_output<TY>::push()
	{
		for (input_type* dest : this->dest_inputs)
		{
			vk_input<TY>* in = (vk_input<TY>*)dest;
			in->X = this->X;
			in->ready = true;
		}
	}

	template <typename TY>
	void vk_output<TY>::signal()
	{
		for (input_type* dest : this->dest_inputs)
		{
			vk_input<TY>* in = (vk_input<TY>*)dest;
			in->X = this->X;
			in->ready = true;

			if (in->owner)
				in->owner_module()->signaled();
		}
	}
}

struct AreaLightInfoStruct
{
	vector<u32> indices;
	u32 element_id;
	u32 face_id;
	u32 intensity;
	core::vector3df surface_normal;
};

class Triangle_Transformer
{
public:

	Triangle_Transformer(soa_struct_2<aligned_vec3, aligned_vec3>& verts, soa_struct<aligned_uint>& indx)
		: vertices_soa{ verts }, indices_soa{ indx } {}

	u16 indexed(u16 v_i)
	{
		return indices_soa.data[v_i].x;
	}

	u16 indexed(u16 v_i, u16 offset)
	{
		return indices_soa.data[v_i + offset].x;
	}

	float floor_y_value(float y, float lm_height)
	{
		return (floor(lm_height * y) + 0.5) / lm_height;
	}

	float floor_x_value(float x, float lm_width)
	{
		return (floor(lm_width * x) + 0.5) / lm_width;
	}

	bool get_uvs_for_triangle(int triangle_no, int lm_size, vector3df& w0, vector3df& w1, vector3df& w2);

	//CPU replica of the lightmap shaders' scanline loop: number of texels one workgroup iterates over for this triangle
	u32 count_texels(u32 index_offset, u32 lm_size);

	const soa_struct_2<aligned_vec3, aligned_vec3>& vertices_soa;
	const soa_struct<aligned_uint>& indices_soa;
};

class Geometry_Assets
{
public:
	Geometry_Assets(geometry_scene* g_scene, Lightmap_Configuration*);

	soa_struct_2<aligned_vec3, aligned_vec3> vertices_soa;
	soa_struct<aligned_uint> indices_soa;
	soa_struct<MeshIndex_Chunk> surface_index;
	std::vector<triangle_b> master_triangle_list;
	std::vector<aligned_uint> triangle_edges;
	GPU_Triangle_List_Data triangle_lists[GPU_TRIS_COUNT];   //one per channel, see gpu_triangle_lists.h
	std::vector<AreaLightInfoStruct> area_lights;

	//set from a Reflected_SunlightNode in the scene, if there is one
	bool has_sun_node = false;
	vector3df sun_direction{ 0,1,0 };	//toward the sun

	GPU_Triangle_List_Data& get_triangle_list(int channel) { return triangle_lists[channel]; }
	BVH_structure_triangles bvh;
	//selected_triangle_index is the index of the triangle's first index (into indices_soa.data),
	//selected_triangle_mg is the material / final mesh buffer it belongs to
	bool has_selected_triangle = false;
	int selected_triangle_index = 0;
	int selected_triangle_mg = 0;
	vector3df selected_triangle_bary_coords{ 0,0,0 };

	//modules write debug lines / points here; Lightmap_Routine copies them to the scene's
	//special_graph, which the 3D panel draws in Triangles view
	LineHolder debug_graph;

};

class Vulkan_App;

enum
{
	VK_MODULE_NOT_RAN = 0,
	VK_MODULE_RAN
};

//owning slot in Vulkan_Workflow::items (serialized via TypeDescriptor_VkMod_Reference)
using VkMod_Reference = tkt_owned<Vulkan_Module>;

class Vulkan_Module : public tkt_graph_node
{
public:

	Vulkan_Module();

	virtual void initialize(Vulkan_App* vulkan);

	void createComputePipeline(const char* shader_path);

	virtual void run() {}
	void timed_run();
	//bool load_resources();
	bool all_resources_ready();
	bool signaled();
	void run_and_push();

	//port owners (set_port_owners) plus forwarded outputs; module constructors call it
	void set_ptrs();

	Vulkan_App* vulkan = NULL;
	MyDevice* m_device = NULL;
	MyDescriptorPool* m_DescriptorPool = NULL;

	VkPipelineLayout pipelineLayout;
	std::vector<VkDescriptorSet> descriptorSets;
	MyDescriptorSetLayout* descriptorSetLayout = NULL;
	ComputePipeline* pipeline = NULL;

	//Raytracing workload, filled in by modules that trace rays (estimated on the CPU, see count_texels)
	u64 texels_shaded = 0;
	u64 rays_traced = 0;

	int my_status = VK_MODULE_NOT_RAN;
	bool enabled = true;

	static reflect::Vulkan_Reflection_Factory factory;

	REFLECT_VKMOD()
};

//A module that lights the lightmap images (AreaLight, Sunlight, BouncedLight). Not reflected
//itself: Vulkan_Module stays the reflected root, so each subclass reflects edge_correction as
//a setting (REFLECT_GRAPH_SETTING) in its own block. Its images_out is what
//Vulkan_Workflow::expand_for_run puts the edge correction after
class Lighting_Module : public Vulkan_Module
{
public:
	bool edge_correction = true;	//run a Lightmap_Edges_Module on the output
};

inline Vulkan_Module* reflect::vk_input_base::owner_module() const
{
	return static_cast<Vulkan_Module*>(owner);
}

class Geometry_Module;

struct Module_Run_Stats
{
	std::string name;
	double wall_ms;
	DispatchStats dispatches;
	u64 texels_shaded;
	u64 rays_traced;
};

class Vulkan_App
{
public:

	Vulkan_App(Geometry_Assets* geo_assets, Lightmap_Configuration* configuration, video::IVideoDriver* driver);

	void initVulkan();
	void cleanup();
	void status();
	void run_workflow();
	void print_run_stats(double total_ms);

	void createDescriptorPool();
	void createCommandBuffers();

	vkImageArrayResource* create_imageArray(int n_layers, int width, int height, VkImageUsageFlags flags, reflect::output_type*);
	vkMultiImageResource* create_multiImage(int n_layers, int width, int height, VkImageUsageFlags flags, reflect::output_type*);
	vkImageResource* create_image(int width, int height, VkImageUsageFlags flags, reflect::output_type*);
	vkBufferResource* create_buffer(VkDeviceSize bufferSize, VkBufferUsageFlags flags, reflect::output_type*);

	template<typename T>
	Vulkan_Module* create_module();


	std::vector<VkCommandBuffer> commandBuffers;
	MyDescriptorPool* m_DescriptorPool = NULL;
	MyDevice* m_device = NULL;
	std::vector<Vulkan_Module*> all_modules;
	std::vector<vkMemoryResource*> resources;
	std::vector<Module_Run_Stats> run_stats;

	video::IVideoDriver* driver;
	Lightmap_Configuration* configuration;
	Geometry_Module* geo_module = NULL;
	Geometry_Assets* geo_assets;
};

template<typename T>
Vulkan_Module* Vulkan_App::create_module()
{
	reflect::TypeDescriptor_Struct* descriptor = &T::Reflection;

	void* mem = malloc(descriptor->size);
	T* module = (T*)mem;

	new(module) T();
	module->initialize(this);

	return module;
}

//The lightmap workflow. Connection editing, saving and loading come from tkt_graph;
//this adds running it and the image-layout transition modules
class Vulkan_Workflow : public tkt_graph<Vulkan_Module>
{
public:
	Download_Textures_Module* texture_module = NULL; //not reflected, not owned (it's in items)

	void make_default_workflow();
	void initialize_and_run(Vulkan_App* vulkan);

	//connects every unconnected system port (REFLECT_SYSTEM_PORT) to the geometry module's
	//output of the same name. Only for a run copy: the geometry module isn't in the graph,
	//so these connections aren't saved
	void bind_system_ports(Geometry_Module* geo);

	//adds the internal modules (GRAPH_FLAG_INTERNAL) the edited graph leaves implicit: a
	//Lightmap_Edges_Module after each Lighting_Module with edge_correction. Only for a run copy
	void expand_for_run();

	//clone_from (tkt_graph) makes a fresh copy for running; a run mutates module state

	//"TKTVKWF"
	//	version 1: module settings blocks (TypeDescriptor_GraphNode_Struct::serialize)
	//	version 2: edge correction is a lighting module setting; older files' Edge Correction
	//	           modules are spliced out on load (onLoaded)
	const char* file_magic() const override;
	u32 file_version() const override { return 2; }
	bool version_has_settings(u32 version) const override { return version >= 1; }

	void onLoaded(u32 version) override;
	void onItemRemoved(Vulkan_Module* mod) override;

	REFLECT_GRAPH()

protected:
	//multi-image <-> image-array
	bool can_bridge(reflect::output_type* out, reflect::input_type* in) const override;
	Vulkan_Module* make_transition_node(reflect::output_type* out, reflect::input_type* in) override;
};

//What the graph view shows of a Vulkan_Workflow (tkt_graph_presenter.h). The defaults so far:
//transition modules are hidden and wires drawn through them; geometry inputs (system ports,
//bound by bind_system_ports) are hidden while there's only the one geometry source
class Vulkan_Workflow_Presenter : public tkt_graph_presenter_for<Vulkan_Module>
{
public:
	//every registered module type (the add-module menu greys out Vulkan_Module and Geometry_Module: GRAPH_FLAG_NO_ADD)
	void get_node_types(std::vector<reflect::TypeDescriptor_Struct*>& types) override
	{
		types = Vulkan_Module::factory.getAllTypes();
	}

	tkt_graph_node* add_node(reflect::TypeDescriptor_Struct* type, reflect::vector2i pos) override
	{
		if (!graph || !can_add_node_type(type))
			return NULL;

		Vulkan_Module* mod = static_cast<reflect::TypeDescriptor_VkMod_Struct*>(type)->getNew();
		if (!mod)
			return NULL;

		mod->pos = pos;
		graph->add(mod);
		graph->setSelected(std::vector<Vulkan_Module*>{ mod });
		return mod;
	}
};


#endif