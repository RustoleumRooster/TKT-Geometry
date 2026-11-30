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
#include "tkt_set.h"
#include "tkt_reflection_factory.h"
#include "gpu_triangle_lists.h"


class GeometryStack;
class geometry_scene;
class MyDescriptorPool;
class Lightmap_Configuration;
class Download_Textures_Module;
class Vulkan_Module;

void Lightmap_Routine(geometry_scene*, Lightmap_Configuration*, std::vector<irr::video::ITexture*>&, Lightmap_Configuration*);


class Module_GUI_Element;
class System_GUI_Element;
class Light_System_Base;
class CachedText;
class AGG_TT_Font;

namespace reflect 
{

	struct input_type;
	struct output_type;

	struct TypeDescriptor_VkWorkflow_Struct : TypeDescriptor_Struct
	{
		bool placeable;
		//Reflected_SceneNode* (*create_func)(USceneNode* parent, geometry_scene*, irr::scene::ISceneManager* smgr, int id, const irr::core::vector3df& pos);
		TypeDescriptor_VkWorkflow_Struct(void (*init)(TypeDescriptor_Struct*))
			: TypeDescriptor_Struct(init)
		{}

		virtual void serialize(std::ofstream& f, const void* obj) override;
		// {
		//		TypeDescriptor_Struct::serialize(f, obj);
		//}

		virtual void deserialize(std::ifstream& f, void* obj) override;
		//{
		//	TypeDescriptor_Struct::deserialize(f, obj);
		//}


	};

	struct TypeDescriptor_VkMod_Struct : TypeDescriptor_Struct
	{
		bool placeable;
		//Reflected_SceneNode* (*create_func)(USceneNode* parent, geometry_scene*, irr::scene::ISceneManager* smgr, int id, const irr::core::vector3df& pos);
		TypeDescriptor_VkMod_Struct(void (*init)(TypeDescriptor_Struct*));
		Vulkan_Module* (*getNew)();
		int flags;

		gui::IGUIElement* get_gui_element(System_GUI_Element* system, Light_System_Base* base, gui::IGUIEnvironment* environment, s32 id, core::rect<s32> rectangle, void* obj);
		int addComponents(Light_System_Base*, gui::IGUIEnvironment*, gui::IGUIElement*, CachedText&, vector2di, void* obj);
		int calculate_height();
		input_type* get_input0(void* obj);
		output_type* get_output0(void* obj);

		//Members are written in order, except settings (REFLECT_VKMOD_SETTING), which follow
		//as a block of (name, byte length, value). Settings are matched by name on load, so a
		//module can gain, lose or reorder settings without breaking saved workflows.
		virtual void serialize(std::ofstream& f, const void* obj) override;
		virtual void deserialize(std::ifstream& f, void* obj) override;

		//workflow file version being read, set by Vulkan_Workflow::load.
		//0 = files from before settings existed (no settings blocks)
		static int load_version;
	};

	//true if the member is a port. Members can be any reflected type (settings are
	//primitives), so check the descriptor's kind before reading inherited_type
	bool is_input_member(const Member& m);
	bool is_output_member(const Member& m);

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


//a module setting, editable in the module properties widget and saved with the workflow
#define REFLECT_VKMOD_SETTING(name, display_name) \
			REFLECT_STRUCT_MEMBER(name) \
			REFLECT_STRUCT_MEMBER_FLAG(FLAG_VKMOD_SETTING) \
			REFLECT_STRUCT_MEMBER_ALIAS(display_name)

#define REFLECT_VKMOD_FLAG(f) \
			((reflect::TypeDescriptor_VkMod_Struct*)typeDesc)->flags |= f;

#define REFLECT3() \
        virtual reflect::TypeDescriptor_Struct* GetDynamicReflection(); \
        friend struct reflect::DefaultResolver; \
        static reflect::TypeDescriptor_Struct Reflection; \
        static void initReflection(reflect::TypeDescriptor_Struct*); \

#define REFLECT_STRUCT3_BEGIN(type) \
        reflect::TypeDescriptor_Struct type::Reflection{type::initReflection}; \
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

#define REFLECT_STRUCT3_END() \
		}

#define REFLECT_VKMOD_END() \
		}

#define REFLECT_VK_WORKFLOW() \
        virtual reflect::TypeDescriptor_Struct* GetDynamicReflection(); \
        friend struct reflect::DefaultResolver; \
        static reflect::TypeDescriptor_VkWorkflow_Struct Reflection; \
        static void initReflection(reflect::TypeDescriptor_Struct*); 

#define REFLECT_VK_WORKFLOW_BEGIN(type) \
        reflect::TypeDescriptor_VkWorkflow_Struct type::Reflection{type::initReflection}; \
        reflect::TypeDescriptor_Struct* type::GetDynamicReflection() {\
            return &type::Reflection;\
            }\
        void type::initReflection(reflect::TypeDescriptor_Struct* typeDesc) { \
            using T = type; \
            typeDesc->name = #type; \
            typeDesc->size = sizeof(T); \
            typeDesc->inherited_type = NULL; \
            typeDesc->name_func = NULL; \
            typeDesc->alias = typeDesc->name;

	#define REFLECT_VKMOD_FLAG_TRANSITION_MODULE	2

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

class Hookup_GUI_Element;

namespace reflect
{

	template <typename TY> struct input;
	template <typename TY> struct output;

	template <typename TY>
	void connect(input<TY>* in, output<TY>* out);

	struct inout_gui_type
	{
		Hookup_GUI_Element* m_gui_element = NULL;
	};

	struct output_type;

	enum {
		INPUT_NOT_CONNECTED,
		INPUT_WAITING,
		INPUT_FINISHED
	};

	struct input_type : public inout_gui_type
	{
		//u64 my_uid = 0;
		
		u64 input_uid = 0;
		std::string input_member;

		//not reflected
		//

		Vulkan_Module* owner = NULL;
		output_type* src_output = NULL;		
		output_type* forward_output = NULL;	
		bool ready = false;				
		int status = INPUT_NOT_CONNECTED;

		u64 forward_uid = 0;

		//the resource struct this port carries (e.g. &vkMultiImageResource::Reflection);
		//ports only connect when these match, or a transition module can bridge them
		virtual const reflect::TypeDescriptor_Struct* resource_type() const { return NULL; }

		REFLECT3()
	};

	struct output_type : public inout_gui_type
	{
		//u64 my_uid = 0;
		std::vector<u64> output_uids;
		std::vector<std::string> output_member;

		//not reflected
		//
		virtual void consume(input_type*) = 0;
		Vulkan_Module* owner = NULL;
		std::vector<input_type*> dest_inputs;	
		bool ready = false;						

		virtual void signal() = 0;
		virtual void push() = 0;

		virtual const reflect::TypeDescriptor_Struct* resource_type() const { return NULL; }

		REFLECT3()
	};

	template <typename TY>
	struct input : public input_type
	{
		input() {}

		u64 old_uid;	//not reflected
		TY* X = NULL;			//not reflected

		//virtual bool load() override;

		virtual const reflect::TypeDescriptor_Struct* resource_type() const override { return &TY::Reflection; }

		virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() { return &input<TY>::Reflection; }
		REFLECT_CUSTOM_STRUCT()
	};

	template <typename TY>
	struct output : public output_type
	{
		output() {}

		virtual void consume(input_type*);

		std::vector<u64> old_uids;	//not reflected
		TY* X = NULL;						

		virtual void signal() override;
		virtual void push() override;

		virtual const reflect::TypeDescriptor_Struct* resource_type() const override { return &TY::Reflection; }

		virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() { return &output<TY>::Reflection; }
		REFLECT_CUSTOM_STRUCT()
	};


	void connect(output<vkImageArrayResource>* in, input<vkMultiImageResource>* out);
	void connect(output<vkMultiImageResource>* in, input<vkImageArrayResource>* out);

	//Port wiring. A connection lives in both ports and must stay in step:
	//	output: dest_inputs[i] / output_uids[i] / output_member[i]  (parallel; uids + members are saved)
	//	input:  src_output, input_uid, input_member, status
	//Ports need their owner set (Vulkan_Module::set_ptrs, called by module constructors).

	//Connects out -> in. An input has one source, so in's old connection is dropped first;
	//an output can feed any number of inputs. Refuses (returns false) when either port has no
	//owner, both are on the same module, or the resource types differ. No cycle check: see
	//Vulkan_Workflow::connect for the editor-level checks.
	bool connect_ports(output_type* out, input_type* in);

	//drops in's connection, if it has one
	void disconnect_port(input_type* in);

	//drops every connection from out
	void disconnect_output(output_type* out);

	template <typename TY>
	void connect( output<TY>* out, input<TY>* in)
	{
		connect_ports(out, in);
	}

	template <typename TY>
	void output<TY>::consume(input_type* in)
	{
		X->consume(in);
	}

	//hand X to every connected input; signal() also lets each destination module run.
	//dest_inputs holds the live connections (input owners are set by set_ptrs), so no uid lookup
	template <typename TY>
	void output<TY>::push()
	{
		for (input_type* dest : this->dest_inputs)
		{
			input<TY>* in = (input<TY>*)dest;
			in->X = this->X;
			in->ready = true;
		}
	}

	template <typename TY>
	void output<TY>::signal()
	{
		for (input_type* dest : this->dest_inputs)
		{
			input<TY>* in = (input<TY>*)dest;
			in->X = this->X;
			in->ready = true;

			if (in->owner)
				in->owner->signaled();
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

class Vulkan_Module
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
	void set_ptrs();

	reflect::input_type* get_input_by_name(std::string);

	Vulkan_App* vulkan = NULL;
	MyDevice* m_device = NULL;
	MyDescriptorPool* m_DescriptorPool = NULL;

	VkPipelineLayout pipelineLayout;
	std::vector<VkDescriptorSet> descriptorSets;
	MyDescriptorSetLayout* descriptorSetLayout = NULL;
	ComputePipeline* pipeline = NULL;

	u64 m_uid;
	u64 UID() const { return m_uid; }

	//called by the properties editor around edits (tkt_properties_base)
	virtual void preEdit() {}
	virtual void postEdit() {}

	//Raytracing workload, filled in by modules that trace rays (estimated on the CPU, see count_texels)
	u64 texels_shaded = 0;
	u64 rays_traced = 0;

	int my_status = VK_MODULE_NOT_RAN;
	bool enabled = true;

	static reflect::Vulkan_Reflection_Factory factory;

	reflect::vector2i pos{ 0,0 };

	REFLECT_VKMOD()
};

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

//owns its modules (tkt_owning_set::items, the reflected/serialized list)
class Vulkan_Workflow : public tkt_owning_set<Vulkan_Module>
{
public:
	Download_Textures_Module* texture_module = NULL; //not reflected, not owned (it's in items)

	void make_default_workflow();
	void initialize_and_run(Vulkan_App* vulkan);

	bool save(const std::string& fname);
	bool load(const std::string& fname); //replaces any modules already in the workflow
	bool clone_from(Vulkan_Workflow* src); //fresh copy for running; a run mutates module state

	//==========================================
	// Editing connections (node graph editor)
	//
	// Transition modules (REFLECT_VKMOD_FLAG_TRANSITION_MODULE) are hidden in the graph view:
	// connect() adds one when the port types differ but can be bridged, and disconnect() /
	// remove_module() delete any that are left with nothing to bridge.

	//NULL if out -> in is allowed, otherwise the reason it isn't
	const char* check_connection(reflect::output_type* out, reflect::input_type* in);

	//replaces in's current connection; false (and prints why) if check_connection refuses
	bool connect(reflect::output_type* out, reflect::input_type* in);

	//drops in's connection, and the transition module it went through, if any
	void disconnect(reflect::input_type* in);

	//drops every connection from out, removing transition modules it fed
	void disconnect_output(reflect::output_type* out);

	//drops every connection to and from mod
	void disconnect_all(Vulkan_Module* mod);

	//removes and deletes mod, plus transition modules that only served it
	bool remove_module(Vulkan_Module* mod);

	bool contains(Vulkan_Module* mod) const;
	static bool is_transition_module(Vulkan_Module* mod);

	void onItemRemoved(Vulkan_Module* mod) override;

	REFLECT_VK_WORKFLOW()
};


#endif