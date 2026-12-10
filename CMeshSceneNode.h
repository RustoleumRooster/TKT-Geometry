// Copyright (C) 2002-2012 Nikolaus Gebhardt
// This file is part of the "Irrlicht Engine".
// For conditions of distribution and use, see copyright notice in irrlicht.h

#ifndef __C_MESH_SCENE_NODE_H_INCLUDED__
#define __C_MESH_SCENE_NODE_H_INCLUDED__

#include "IMeshSceneNode.h"
#include "IMesh.h"
#include <vector>

struct TextureInfo;

namespace irr
{
namespace scene
{

	class CMeshSceneNode : public IMeshSceneNode
	{
	public:

		//! constructor
		CMeshSceneNode(IMesh* mesh, ISceneNode* parent, ISceneManager* mgr,	s32 id,
			const core::vector3df& position = core::vector3df(0,0,0),
			const core::vector3df& rotation = core::vector3df(0,0,0),
			const core::vector3df& scale = core::vector3df(1.0f, 1.0f, 1.0f));

		//! destructor
		virtual ~CMeshSceneNode();

		//! frame
		virtual void OnRegisterSceneNode();

		//! renders the node.
		virtual void render();

		//! returns the axis aligned bounding box of this node
		virtual const core::aabbox3d<f32>& getBoundingBox() const;

		//! returns the material based on the zero based index i. To get the amount
		//! of materials used by this scene node, use getMaterialCount().
		//! This function is needed for inserting the node into the scene hirachy on a
		//! optimal position for minimizing renderstate changes, but can also be used
		//! to directly modify the material of a scene node.
		virtual video::SMaterial& getMaterial(u32 i);

		//! returns amount of materials used by this scene node.
		virtual u32 getMaterialCount() const;

		//! Writes attributes of the scene node.
		virtual void serializeAttributes(io::IAttributes* out, io::SAttributeReadWriteOptions* options=0) const;

		//! Reads attributes of the scene node.
		virtual void deserializeAttributes(io::IAttributes* in, io::SAttributeReadWriteOptions* options=0);

		//! Returns type of the scene node
		virtual ESCENE_NODE_TYPE getType() const { return ESNT_MESH; }

		//! Sets a new mesh
		virtual void setMesh(IMesh* mesh);

		//! Returns the current mesh
		virtual IMesh* getMesh(void) { return Mesh; }

		//! Creates shadow volume scene node as child of this node
		//! and returns a pointer to it.
		virtual IShadowVolumeSceneNode* addShadowVolumeSceneNode(const IMesh* shadowMesh,
			s32 id, bool zfailmethod=true, f32 infinity=10000.0f) {return NULL;}

		//! Sets if the scene node should not copy the materials of the mesh but use them in a read only style.
		/* In this way it is possible to change the materials a mesh causing all mesh scene nodes
		referencing this mesh to change too. */
		virtual void setReadOnlyMaterials(bool readonly);

		//! Returns if the scene node should not copy the materials of the mesh but use them in a read only style
		virtual bool isReadOnlyMaterials() const;

		//! Creates a clone of this scene node and its children.
		virtual ISceneNode* clone(ISceneNode* newParent=0, ISceneManager* newManager=0);

		//! Removes a child from this scene node.
		//! Implemented here, to be able to remove the shadow properly, if there is one,
		//! or to remove attached childs.
		virtual bool removeChild(ISceneNode* child);
		void SetBox (core::aabbox3df box);
		void setWireFrame(bool bWire) {this->bWireframe=bWire; }
		bool isWireFrame() const { return bWireframe; }

		//A hidden buffer is skipped by render(); another node draws it instead (eg a
		//CMeshSubsetSceneNode child). The render_special / render_with_material passes still draw it.
		void setBufferHidden(u32 buffer_i, bool hidden);
		bool isBufferHidden(u32 buffer_i) const { return buffer_i < HiddenBuffers.size() && HiddenBuffers[buffer_i]; }
		void clearHiddenBuffers() { HiddenBuffers.clear(); }

		//render(), then render() on every CMeshSubsetSceneNode child: for passes that draw this
		//node directly instead of going through the scene manager
		void render_with_subsets();


		//void setSelected();
		//void setUnselected();

		void render_special(video::SMaterial& material);
		void render_special(int buffer_i, video::SMaterial& material, video::ITexture*);
		void render_with_material(video::SMaterial& material);
		static void initialize_unique_color(video::IVideoDriver* driver);

		void SetFaceTexture(int f_i, TextureInfo* texture);
		void SetFaceMaterialType(int f_i, video::E_MATERIAL_TYPE new_material);
		void copyMaterials();

	protected:

		core::array<video::SMaterial> Materials;
		std::vector<bool> HiddenBuffers;
		core::aabbox3d<f32> Box;
		video::SMaterial ReadOnlyMaterial;

		IMesh* Mesh;
		IShadowVolumeSceneNode* Shadow;

		s32 PassCount;
		bool ReadOnlyMaterials;
		bool bWireframe;

		static video::SColor m_unique_color;
        static video::ITexture* m_color_tex;
	};

	//Renders some of the buffers of a CMeshSceneNode with its own transform, using that node's
	//mesh and materials (so lightmaps and material changes on it apply here too). It is made a
	//child of the source node: it is removed with it, and shares its visibility.
	//Used for movers: the final mesh keeps all its buffers, and each mover renders its own.
	class CMeshSubsetSceneNode : public ISceneNode
	{
	public:

		static const ESCENE_NODE_TYPE NODE_TYPE = (ESCENE_NODE_TYPE)MAKE_IRR_ID('m', 's', 'u', 'b');

		CMeshSubsetSceneNode(CMeshSceneNode* source, const std::vector<u32>& buffers, ISceneManager* mgr, s32 id = -1);

		virtual void OnRegisterSceneNode();
		virtual void render();

		virtual const core::aabbox3d<f32>& getBoundingBox() const { return Box; }

		virtual u32 getMaterialCount() const { return (u32)Buffers.size(); }
		virtual video::SMaterial& getMaterial(u32 i);

		virtual ESCENE_NODE_TYPE getType() const { return NODE_TYPE; }

		const std::vector<u32>& getBuffers() const { return Buffers; }

		//The vertices are in the source mesh's space, so a mover is placed with a full matrix
		//(eg a rotation about a pivot) instead of position / rotation / scale, which are ignored.
		void setMoverTransform(const core::matrix4& m) { MoverTransform = m; }
		const core::matrix4& getMoverTransform() const { return MoverTransform; }
		virtual core::matrix4 getRelativeTransformation() const { return MoverTransform; }

	protected:

		CMeshSceneNode* Source; //the parent: not grabbed
		std::vector<u32> Buffers;
		core::aabbox3d<f32> Box;
		core::matrix4 MoverTransform; //identity = rest position
	};

} // end namespace scene
} // end namespace irr

#endif

