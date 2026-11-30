#ifndef _ShaderCallbacks_H_
#define _ShaderCallbacks_H_

#include <irrlicht.h>

extern IrrlichtDevice* device;
extern f32 global_clipping_plane[4];
extern float g_time;

#define MAT_COUT(M) std::cout<<M[0]<<" "<<M[1]<<" "<<M[2]<<" "<<M[3]<<"\n"; \
					std::cout<<M[4]<<" "<<M[5]<<" "<<M[6]<<" "<<M[7]<<"\n"; \
					std::cout<<M[8]<<" "<<M[9]<<" "<<M[10]<<" "<<M[11]<<"\n"; \
					std::cout<<M[12]<<" "<<M[13]<<" "<<M[14]<<" "<<M[15]<<"\n"; 

class MyShaderCallBack : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);
	}
};

/*
class MyShaderCallBackEx : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 World = driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorld", World.pointer(), 16);

		core::matrix4 View = driver->getTransform(video::ETS_VIEW);
		services->setVertexShaderConstant("mView", View.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);
	}
};*/

class MyShaderCallBackTwoTextures : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);
	}
};

class MyShaderCallBack2 : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		core::matrix4 invWorldMat;
		driver->getTransform(video::ETS_WORLD).getInverse(invWorldMat);

		{

			video::SLight light;

			f32 lightPos[3 * 8];
			int lightRadius[8];

			int nLights = driver->getDynamicLightCount();

			for (int i = 0; i < nLights; i++)
			{
				light = driver->getDynamicLight(i);
				invWorldMat.transformVect(light.Position);
				lightPos[i * 3] = light.Position.X;
				lightPos[i * 3 + 1] = light.Position.Y;
				lightPos[i * 3 + 2] = light.Position.Z;
				lightRadius[i] = light.Radius;
			}

			nLights = std::min(nLights, 8);

			services->setPixelShaderConstant("nLights", reinterpret_cast<int*>(&nLights), 1);
			services->setPixelShaderConstant("LightPos[0]", reinterpret_cast<f32*>(&lightPos[0]), 8 * 3);
			services->setPixelShaderConstant("LightRadius[0]", reinterpret_cast<int*>(&lightRadius[0]), 8);
		}

	}
};

class LightmapShaderCallback : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);
		

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);
	
	}
};

class AnimatedLightmapShaderCallback : public video::IShaderConstantSetCallBack
{
public:

	//per-buffer values, packed into the material by Reflected_MeshBuffer_AnimatedTexture_SceneNode
	virtual void OnSetMaterial(const video::SMaterial& material) override
	{
		speed = material.MaterialTypeParam;
		scale = material.MaterialTypeParam2;
		ambient = material.Shininess;
	}

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		core::matrix4 World = driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorld", World.pointer(), 16);

		services->setVertexShaderConstant("plane", &global_clipping_plane[0], 4);

		services->setPixelShaderConstant("time", &g_time, 1);
		services->setPixelShaderConstant("speed", &speed, 1);
		services->setPixelShaderConstant("scale", &scale, 1);
		services->setPixelShaderConstant("ambient", &ambient, 1);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);

		TextureLayerID = 2;

		services->setPixelShaderConstant("myTexture3", &TextureLayerID, 1);

	}

	static void initialize();

	static video::ITexture* texture0;

	f32 speed = 1.0;
	f32 scale = 1.0;
	f32 ambient = 0.5;
};

class LightmapNormalShaderCallback : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		core::matrix4 invWorldMat;
		driver->getTransform(video::ETS_WORLD).getInverse(invWorldMat);
		services->setVertexShaderConstant("invWorld", Proj.pointer(), 16);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);

		TextureLayerID = 2;

		services->setPixelShaderConstant("myTexture3", &TextureLayerID, 1);

	}
};

class LightmapShaderCallbackClipped : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 World = driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorld", World.pointer(), 16);

		core::matrix4 View = driver->getTransform(video::ETS_VIEW);
		services->setVertexShaderConstant("mView", View.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		services->setVertexShaderConstant("plane", &global_clipping_plane[0], 4);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);

	}
};

class UnderwaterShaderCallback : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 World = driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorld", World.pointer(), 16);

		core::matrix4 View = driver->getTransform(video::ETS_VIEW);
		services->setVertexShaderConstant("mView", View.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);

		core::vector3df campos = device->getSceneManager()->getActiveCamera()->getAbsolutePosition();

		services->setVertexShaderConstant("CamPos", reinterpret_cast<f32*>(&campos), 3);


		services->setVertexShaderConstant("plane", &global_clipping_plane[0], 4);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);

	}
};

class ProjectionShaderCallback : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

		core::matrix4 worldView = driver->getTransform(video::ETS_VIEW);
		worldView *= driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorldView", worldView.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);


		//core::matrix4 worldView3 = LightMaps_Tool::getLightmaps()->getViewMatrix();

		//worldView3 *= driver->getTransform(video::ETS_WORLD);
		//services->setVertexShaderConstant("mWorldView2", worldView3.pointer(), 16);


		//core::matrix4 Proj3 = LightMaps_Tool::getLightmaps()->getProjectionMatrix();
		//services->setVertexShaderConstant("mProj2", Proj3.pointer(), 16);



		// set texture, for textures you can use both an int and a float setPixelShaderConstant interfaces (You need it only for an OpenGL driver).
		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);


	}

	//core::matrix4 mView;
	//core::matrix4 mProj;
};


class WaterSurfaceShaderCallback : public video::IShaderConstantSetCallBack
{
public:

	//per-buffer animation values, packed into the material by WaterSurface_SceneNode::attach_to_buffer
	virtual void OnSetMaterial(const video::SMaterial& material) override
	{
		speed = material.MaterialTypeParam;
		scale = material.MaterialTypeParam2;
	}

	virtual void OnSetConstants(video::IMaterialRendererServices* services,
		s32 userData)
	{
		video::IVideoDriver* driver = services->getVideoDriver();

core::matrix4 World = driver->getTransform(video::ETS_WORLD);
		services->setVertexShaderConstant("mWorld", World.pointer(), 16);

		core::matrix4 View = driver->getTransform(video::ETS_VIEW);
		services->setVertexShaderConstant("mView", View.pointer(), 16);

		core::matrix4 Proj = driver->getTransform(video::ETS_PROJECTION);
		services->setVertexShaderConstant("mProj", Proj.pointer(), 16);


		core::vector3df campos = device->getSceneManager()->getActiveCamera()->getAbsolutePosition();

		services->setVertexShaderConstant("CamPos", reinterpret_cast<f32*>(&campos), 3);


		services->setVertexShaderConstant("plane", &global_clipping_plane[0], 4);

		s32 TextureLayerID = 0;

		services->setPixelShaderConstant("myTexture", &TextureLayerID, 1);

		TextureLayerID = 1;

		services->setPixelShaderConstant("myTexture2", &TextureLayerID, 1);

		//used by the animated water surface shader only
		TextureLayerID = 2;

		services->setPixelShaderConstant("myTexture3", &TextureLayerID, 1);

		services->setPixelShaderConstant("time", &g_time, 1);
		services->setPixelShaderConstant("speed", &speed, 1);
		services->setPixelShaderConstant("scale", &scale, 1);
	}

	static void initialize();

	static video::ITexture* normal_atlas;

	f32 speed = 1.0;
	f32 scale = 1.0;

	//core::matrix4 mView;
	//core::matrix4 mProj;
};

class CloudsShaderCallBack : public video::IShaderConstantSetCallBack
{
public:

	virtual void OnSetConstants(video::IMaterialRendererServices* services, s32 userData) override;

	static void initialize();

	static video::ITexture* texture0;
	static video::ITexture* texture1;
	static video::ITexture* texture2;

	//sky lookup tables for frag_shader_sky.txt, texture layers 3-6
	static video::ITexture* sky_color;
	static video::ITexture* sky_color_a;
	static video::ITexture* sky_glow;
	static video::ITexture* sky_glow_a;
};



#endif