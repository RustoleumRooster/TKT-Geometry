#pragma once
#ifndef _VK_UTIL_MODULES_H_
#define _VK_UTIL_MODULES_H_

#include <irrlicht.h>
#include <vector>
#include "BufferManager.h"
#include <iterator>
#include "vkDevice.h"
#include "vkModel.h"
#include "vkModules.h"
#include "vk_BVH.h"
#include <vulkan/vulkan.h>
#include "vkDescriptors.h"
#include "vkBufferObject.h"
#include "vkComputePipeline.h"
#include "reflect_custom_types.h"


class GeometryStack;
class geometry_scene;
class MyDescriptorPool;
class Lightmap_Configuration;


class Geometry_Module : public Vulkan_Module
{
public:

	Geometry_Module();

	virtual void initialize(Vulkan_App* vulkan);

	void initBuffers();
	void initTriangleListBuffers();
	void uploadTriangleList(const GPU_Triangle_List_Data& list, reflect::vk_output<vkBufferResource>& port);

	void createIndexBuffer();
	void createVertexBuffer();
	void createUVBuffer();
	void createEdgeBuffer();
	void createNodeBuffer();
	void createOutputBuffer();
	virtual void run();

	reflect::vk_output<vkBufferResource> vertices;
	reflect::vk_output<vkBufferResource> indices;
	reflect::vk_output<vkBufferResource> lm_uvs;
	reflect::vk_output<vkBufferResource> bvh_nodes;
	reflect::vk_output<vkBufferResource> edges;
	reflect::vk_output<vkBufferResource> scratchpad;
	//GPU triangle lists, one port per channel (see gpu_triangle_lists.h)
	reflect::vk_output<vkBufferResource> area_lights;
	reflect::vk_output<vkBufferResource> sky_triangles;

	uint16_t n_indices = 0;
	uint16_t n_vertices = 0;
	uint32_t n_nodes = 0;

	soa_struct_2<aligned_vec3, aligned_vec3>* vertices_soa = NULL;
	soa_struct<aligned_uint>* indices_soa = NULL;
	std::vector<aligned_uint>* triangle_edges = NULL;
	BVH_structure_triangles* bvh = NULL;

	Geometry_Assets* geo_assets;

	REFLECT_VKMOD()
};

class MultiImage_To_ImageArray_Module : public Vulkan_Module
{
public:

	MultiImage_To_ImageArray_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run();
	void createImages();

	Lightmap_Configuration* configuration = NULL;

	reflect::vk_input<vkMultiImageResource> images_in;
	reflect::vk_output<vkImageArrayResource> images_out;

	REFLECT_VKMOD()
};

class ImageArray_To_MultiImage_Module : public Vulkan_Module
{
public:

	ImageArray_To_MultiImage_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run();
	void createImages();

	Lightmap_Configuration* configuration = NULL;

	reflect::vk_input<vkImageArrayResource> images_in;
	reflect::vk_output<vkMultiImageResource> images_out;
	
	REFLECT_VKMOD()
};

class MultiImage_Copy_Module : public Vulkan_Module
{
public:

	MultiImage_Copy_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run();
	void createImages();

	Lightmap_Configuration* configuration = NULL;

	reflect::vk_input<vkMultiImageResource> images_in;
	reflect::vk_output<vkMultiImageResource> images_out;

	REFLECT_VKMOD()
};

class Merge_Images_Module : public Vulkan_Module
{
	struct ShaderParamsInfo {
		uint32_t lightmap_width;
		uint32_t lightmap_height;
	};

public:

	Merge_Images_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	void createDescriptorSetLayout();
	void createDescriptorSets(int);

	virtual void run();
	virtual void execute(u32);
	void createImages();
	void cleanup();

	Lightmap_Configuration* configuration = NULL;

	vkUniformBufferResource ubo;

	reflect::vk_input<vkMultiImageResource> images_in_0;
	reflect::vk_input<vkMultiImageResource> images_in_1;
	reflect::vk_output<vkMultiImageResource> images_out;

	REFLECT_VKMOD()
};

class Create_Lightmap_Images_Module : public Vulkan_Module
{
public:

	Create_Lightmap_Images_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run();
	void createImages();

	Lightmap_Configuration* configuration = NULL;

	reflect::vk_output<vkMultiImageResource> images_out;

	REFLECT_VKMOD()
};

class Create_Texture_Images_Module : public Vulkan_Module
{
public:

	Create_Texture_Images_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	~Create_Texture_Images_Module();

	virtual void run();
	void index_materials(Lightmap_Configuration* configuration);

	Lightmap_Configuration* configuration = NULL;

	reflect::vk_output<vkMultiImageResource> images_out;

	std::vector<video::ITexture*> textures;

	video::IVideoDriver* driver;

	REFLECT_VKMOD()
};

class Lightmap_Edges_Module : public Vulkan_Module
{
	struct ShaderParamsInfo {
		uint32_t lightmap_width;
		uint32_t lightmap_height;
	};

public:

	Lightmap_Edges_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	void createDescriptorSetLayout();
	void createDescriptorSets(int);
	void createComputePipeline();

	virtual void run() override;
	void execute(int);

	Lightmap_Configuration* configuration = NULL;

	MyBufferObject* shaderParamsBufferObject = NULL;

	reflect::vk_input<vkMultiImageResource> images_in;
	reflect::vk_output<vkMultiImageResource> images_out;

	REFLECT_VKMOD()
};

class Load_Textures_Module : public Vulkan_Module
{
public:
	Load_Textures_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run() override;
	void createImages();
	void destroyImages();

	Lightmap_Configuration* configuration = NULL;

	std::vector<VkImage> lightmapImages;
	std::vector<VkDeviceMemory> lightmapsMemory;
	std::vector<VkImageView> lightmapImageViews;

	std::vector<video::ITexture*> textures;
	video::IVideoDriver* driver;
};

class Download_Textures_Module : public Vulkan_Module
{
public:
	Download_Textures_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run() override;

	reflect::vk_input<vkMultiImageResource> images_in;

	std::vector<video::ITexture*> textures;

	video::IVideoDriver* driver;
	Lightmap_Configuration* configuration;

	bool bFlip = false;

	REFLECT_VKMOD()
};

class Download_TextureArray_Module : public Vulkan_Module
{
public:

	Download_TextureArray_Module()
	{
		set_ptrs();
	}

	virtual void initialize(Vulkan_App* vulkan);

	virtual void run() override;

	reflect::vk_input<vkImageArrayResource> images_in;

	std::vector<video::ITexture*> textures;

	video::IVideoDriver* driver;
	Lightmap_Configuration* configuration;

	bool bFlip = false;

	REFLECT_VKMOD()
};


#endif