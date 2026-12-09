#pragma once
#ifndef _TKT_GRAPH_H_
#define _TKT_GRAPH_H_

#include <vector>
#include <string>
#include <fstream>
#include <cstring>
#include <cstdio>
#include <iostream>
#include <algorithm>
#include "Reflection.h"
#include "reflected_nodes.h"    //reflect::vector2i
#include "tkt_set.h"

//================================================================
// Node graphs with typed ports
//
// A tkt_graph<NodeT> owns nodes (tkt_graph_node subclasses). A node's
// ports are reflected members deriving from reflect::input_type /
// reflect::output_type; the graph finds them through reflection, so a
// node type only has to declare and reflect its port members.
//
// This layer is only topology: which output feeds which input, checked
// by port type. What a connection means at run time (data passed along,
// events fired) belongs to the implementation:
//   Vulkan_Workflow (vkModules.h) - lightmap dataflow, ports carry GPU resources
//
// Saved state: each port saves its connections by (node uid, member
// name); tkt_graph::resolve_connections rebuilds the live pointers after
// loading. Settings (REFLECT_GRAPH_SETTING) are saved by name.
//

class tkt_graph_node;

namespace reflect
{
	struct output_type;

	//Port wiring. A connection lives in both ports and must stay in step:
	//	output: dest_inputs[i] / output_uids[i] / output_member[i]  (parallel; uids + members are saved)
	//	input:  src_output, input_uid, input_member
	//Ports need their owner set (tkt_graph_node::set_port_owners, called by node constructors).
	//
	//Port types reflect input_uid / input_member (or output_uids / output_member) themselves
	//and INHERIT_FROM(reflect::input_type) (or output_type); that's how is_input_member and
	//is_output_member recognise them.

	struct input_type
	{
		irr::u64 input_uid = 0;
		std::string input_member;

		//not reflected
		tkt_graph_node* owner = NULL;
		output_type* src_output = NULL;

		bool is_connected() const { return src_output != NULL; }

		//what this port carries (e.g. &vkMultiImageResource::Reflection); ports only connect
		//when these match, unless the graph can bridge them with a transition node
		virtual const reflect::TypeDescriptor_Struct* port_type() const { return NULL; }

		virtual ~input_type() {}

		REFLECT3()
	};

	struct output_type
	{
		std::vector<irr::u64> output_uids;
		std::vector<std::string> output_member;

		//not reflected
		tkt_graph_node* owner = NULL;
		std::vector<input_type*> dest_inputs;

		virtual const reflect::TypeDescriptor_Struct* port_type() const { return NULL; }

		virtual ~output_type() {}

		REFLECT3()
	};

	//true if the member is a port. Members can be any reflected type (settings are
	//primitives), so these check the descriptor's kind before reading inherited_type
	bool is_input_member(const Member& m);
	bool is_output_member(const Member& m);

	//Connects out -> in. An input has one source, so in's old connection is dropped first;
	//an output can feed any number of inputs. Refuses (returns false) when either port has no
	//owner, both are on the same node, or the port types differ. No cycle check: see
	//tkt_graph::connect for the editor-level checks.
	bool connect_ports(output_type* out, input_type* in);

	//drops in's connection, if it has one
	void disconnect_port(input_type* in);

	//drops every connection from out
	void disconnect_output(output_type* out);

	//========================================================================================
	// Node type descriptor
	//

	//hidden in the graph view; only exists to convert one port type to another
	#define GRAPH_FLAG_TRANSITION_NODE 2

	//never in an edited graph: only inserted into run copies (e.g. Vulkan_Workflow::expand_for_run).
	//Hidden in the graph view, and not to be offered by an editor's add-node menu
	#define GRAPH_FLAG_INTERNAL 4

	//can be in an edited graph, but an editor's add-node menu doesn't offer it (greyed out):
	//abstract bases, and nodes the graph's host provides. Not inherited by derived types
	#define GRAPH_FLAG_NO_ADD 8

	struct TypeDescriptor_GraphNode_Struct : TypeDescriptor_Struct
	{
		//no initializer: the base constructor runs init() (REFLECT_GRAPH_FLAG) first, and a
		//default member initializer would then reset it. Descriptors are statics, so it starts at 0
		int flags;

		TypeDescriptor_GraphNode_Struct(void (*init)(TypeDescriptor_Struct*))
			: TypeDescriptor_Struct(init)
		{}

		input_type* get_input0(void* obj);
		output_type* get_output0(void* obj);

		//Members are written in order, except settings (REFLECT_GRAPH_SETTING), which follow
		//as a block of (name, byte length, value). Settings are matched by name on load, so a
		//node type can gain, lose or reorder settings without breaking saved graphs.
		virtual void serialize(std::ofstream& f, const void* obj) override;
		virtual void deserialize(std::ifstream& f, void* obj) override;

		//false while loading a file from before settings blocks existed, set by tkt_graph::load
		static bool load_settings_blocks;
	};

	//========================================================================================
	// Graph descriptor: deserializing a graph rebuilds its connections afterwards
	//

	struct TypeDescriptor_Graph_Struct : TypeDescriptor_Struct
	{
		void (*post_load)(void* obj);	//no initializer, see TypeDescriptor_GraphNode_Struct::flags

		TypeDescriptor_Graph_Struct(void (*init)(TypeDescriptor_Struct*))
			: TypeDescriptor_Struct(init)
		{}

		virtual void deserialize(std::ifstream& f, void* obj) override
		{
			TypeDescriptor_Struct::deserialize(f, obj);
			if (post_load)
				post_load(obj);
		}
	};
}

//a node setting, editable in the properties widget and saved with the graph by name
#define REFLECT_GRAPH_SETTING(name, display_name) \
			REFLECT_STRUCT_MEMBER(name) \
			REFLECT_STRUCT_MEMBER_FLAG(FLAG_GRAPH_SETTING) \
			REFLECT_STRUCT_MEMBER_ALIAS(display_name)

//an input the graph's host connects at run time (e.g. Vulkan_Workflow::bind_system_ports),
//matched to a host output by member name. Hidden in the graph view (tkt_graph_presenter)
#define REFLECT_SYSTEM_PORT(name) \
			REFLECT_STRUCT_MEMBER(name) \
			REFLECT_STRUCT_MEMBER_FLAG(FLAG_SYSTEM_PORT)

//sets a GRAPH_FLAG_ on a node type, inside its reflection block
#define REFLECT_GRAPH_FLAG(f) \
			((reflect::TypeDescriptor_GraphNode_Struct*)typeDesc)->flags |= f;

//in a tkt_graph subclass's body
#define REFLECT_GRAPH() \
        virtual reflect::TypeDescriptor_Struct* GetDynamicReflection(); \
        friend struct reflect::DefaultResolver; \
        static reflect::TypeDescriptor_Graph_Struct Reflection; \
        static void initReflection(reflect::TypeDescriptor_Struct*);

//in the .cpp; reflect "items" (tkt_owning_set::items) between this and REFLECT_STRUCT_END()
#define REFLECT_GRAPH_BEGIN(type) \
        reflect::TypeDescriptor_Graph_Struct type::Reflection{type::initReflection}; \
        reflect::TypeDescriptor_Struct* type::GetDynamicReflection() {\
            return &type::Reflection;\
            }\
        void type::initReflection(reflect::TypeDescriptor_Struct* typeDesc) { \
            using T = type; \
            typeDesc->name = #type; \
            typeDesc->size = sizeof(T); \
            typeDesc->inherited_type = NULL; \
            typeDesc->name_func = NULL; \
            typeDesc->alias = typeDesc->name; \
            ((reflect::TypeDescriptor_Graph_Struct*)typeDesc)->post_load = [](void* obj) { ((type*)obj)->resolve_connections(); };

//================================================================
// tkt_graph_node
//
// Base of every node type. The implementation's root node class reflects
// pos and m_uid (they're the node's saved identity and graph position),
// e.g. REFLECT_STRUCT_MEMBER(pos) REFLECT_STRUCT_MEMBER(m_uid) in
// Vulkan_Module's reflection block.
//
// Constructors must call set_port_owners() (or a subclass's wrapper of it).
//
class tkt_graph_node
{
public:
	tkt_graph_node();
	virtual ~tkt_graph_node() {}

	virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() = 0;

	irr::u64 m_uid;
	irr::u64 UID() const { return m_uid; }

	reflect::vector2i pos{ 0,0 };	//in the graph view

	//called by the properties editor around edits (tkt_properties_base)
	virtual void preEdit() {}
	virtual void postEdit() {}

	//points every port's owner at this node
	void set_port_owners();

	//only ports: connections are saved by member name, settings are never connected
	reflect::input_type* get_input_by_name(const std::string& name);
	reflect::output_type* get_output_by_name(const std::string& name);

	reflect::input_type* get_input0();
	reflect::output_type* get_output0();

	bool is_transition_node();
	bool is_internal_node();	//GRAPH_FLAG_INTERNAL

	//calls f(input_type*) / g(output_type*) for each port, in member order
	template <typename IN_F, typename OUT_F>
	void for_each_port(IN_F f, OUT_F g)
	{
		reflect::TypeDescriptor_Struct* tD = GetDynamicReflection();
		for (reflect::Member& m : tD->members)
		{
			if (reflect::is_input_member(m))
				f((reflect::input_type*)m.get(this));
			else if (reflect::is_output_member(m))
				g((reflect::output_type*)m.get(this));
		}
	}
};

//true if to is from, or is downstream of it
bool tkt_graph_reaches(tkt_graph_node* from, tkt_graph_node* to);

//================================================================
// tkt_graph<NodeT>
//
// Owns its nodes (tkt_owning_set::items, the reflected / serialized list).
// A subclass uses REFLECT_GRAPH() / REFLECT_GRAPH_BEGIN, reflects items,
// and supplies file_magic / file_version.
//
// Transition nodes (GRAPH_FLAG_TRANSITION_NODE) are hidden in the graph view:
// connect() adds one when the port types differ but can_bridge() them, and
// disconnect() / remove_node() delete any that are left with nothing to bridge.
//
template <typename NodeT>
class tkt_graph : public tkt_owning_set<NodeT>
{
public:
	virtual reflect::TypeDescriptor_Struct* GetDynamicReflection() = 0;

	//==========================================
	// Files
	//
	// Files start with file_magic() (8 bytes) + u32 version. Files from before the header
	// start straight with the node count (a small size_t), which can't match the magic;
	// they load as version 0.

	virtual const char* file_magic() const = 0;	//8 chars, including the terminator
	virtual irr::u32 file_version() const = 0;

	//whether nodes in a file of this version have settings blocks
	virtual bool version_has_settings(irr::u32 /*version*/) const { return true; }

	bool save(const std::string& fname);
	bool load(const std::string& fname); //replaces any nodes already in the graph
	bool clone_from(tkt_graph<NodeT>* src); //fresh copy, e.g. for running

	//after load() has read the nodes and their connections; version is the file's, so an
	//implementation can upgrade graphs from older files (clone_from always gives file_version())
	virtual void onLoaded(irr::u32 /*version*/) {}

	//rebuilds the live connections from the saved uids / member names, after deserializing.
	//Entries that don't resolve are dropped.
	void resolve_connections();

	//==========================================
	// Editing connections (node graph editor)
	//

	//NULL if out -> in is allowed, otherwise the reason it isn't
	const char* check_connection(reflect::output_type* out, reflect::input_type* in);

	//replaces in's current connection; false (and prints why) if check_connection refuses
	bool connect(reflect::output_type* out, reflect::input_type* in);

	//drops in's connection, and the transition node it went through, if any
	void disconnect(reflect::input_type* in);

	//drops every connection from out, removing transition nodes it fed
	void disconnect_output(reflect::output_type* out);

	//drops every connection to and from node
	void disconnect_all(NodeT* node);

	//removes and deletes node, plus transition nodes that only served it
	bool remove_node(NodeT* node);

	//==========================================
	// Rewiring around pass-through nodes (one input, one output: get_input0 / get_output0)
	//
	// Both go through connect(), so transition nodes are added and cleaned up as needed.
	//

	//the inputs out feeds, following through transition nodes
	void downstream_inputs(reflect::output_type* out, std::vector<reflect::input_type*>& dests);

	//the output feeding in, following back through transition nodes; NULL if none
	reflect::output_type* upstream_output(reflect::input_type* in);

	//adds node and puts it between out and everything out feeds. False if out -> node can't
	//connect, in which case node is removed (and deleted) again
	bool insert_after(reflect::output_type* out, NodeT* node);

	//removes (and deletes) node, connecting its source straight to everything it fed
	bool splice_out(NodeT* node);

	bool contains(const tkt_graph_node* node) const;
	static bool is_transition_node(tkt_graph_node* node) { return node && node->is_transition_node(); }

	//Only disconnects: removing other items from here would re-enter remove() / clear() while
	//they iterate items (remove_node handles neighbouring transition nodes)
	void onItemRemoved(NodeT* node) override { disconnect_all(node); }

protected:
	//==========================================
	// Policy, for the implementation
	//

	//false: check_connection refuses connections that would close a loop
	virtual bool allows_cycles() const { return false; }

	//true if out and in have different port types that a transition node can convert
	virtual bool can_bridge(reflect::output_type* /*out*/, reflect::input_type* /*in*/) const { return false; }

	//a new transition node from out's port type to in's (not yet added), or NULL
	virtual NodeT* make_transition_node(reflect::output_type* /*out*/, reflect::input_type* /*in*/) { return NULL; }

	static NodeT* node_of(reflect::input_type* in) { return static_cast<NodeT*>(in->owner); }
	static NodeT* node_of(reflect::output_type* out) { return static_cast<NodeT*>(out->owner); }
};

//================================================================
// tkt_graph<NodeT> implementation
//

template <typename NodeT>
bool tkt_graph<NodeT>::save(const std::string& fname)
{
	std::ofstream wf(fname, std::ios::out | std::ios::binary);

	if (!wf)
	{
		std::cout << "Cannot open file " << fname << "\n";
		return false;
	}

	irr::u32 version = file_version();
	wf.write(file_magic(), 8);
	wf.write((char*)&version, sizeof(irr::u32));

	GetDynamicReflection()->serialize(wf, this);

	return wf.good();
}

template <typename NodeT>
bool tkt_graph<NodeT>::load(const std::string& fname)
{
	std::ifstream rf(fname, std::ios::in | std::ios::binary);

	if (!rf)
	{
		std::cout << "Cannot open file " << fname << "\n";
		return false;
	}

	irr::u32 version = 0;
	{
		char magic[8] = {};
		rf.read(magic, sizeof(magic));

		if (rf && memcmp(magic, file_magic(), sizeof(magic)) == 0)
			rf.read((char*)&version, sizeof(irr::u32));
		else
		{
			rf.clear();
			rf.seekg(0);
		}
	}

	if (version > file_version())
	{
		std::cout << fname << ": file version " << version << " is newer than this editor reads ("
			<< file_version() << ")\n";
		return false;
	}

	//deserializing resizes items over the existing pointers, so free those first
	this->clear();

	reflect::TypeDescriptor_GraphNode_Struct::load_settings_blocks = version_has_settings(version);
	GetDynamicReflection()->deserialize(rf, this);	//resolves connections (post_load)
	reflect::TypeDescriptor_GraphNode_Struct::load_settings_blocks = true;

	onLoaded(version);

	return true;
}

template <typename NodeT>
bool tkt_graph<NodeT>::clone_from(tkt_graph<NodeT>* src)
{
	//round trip through the serializer, which only takes file streams
	const char* tmp_name = "tkt_graph_clone.tmp";

	if (!src || !src->save(tmp_name))
		return false;

	bool ok = load(tmp_name);
	std::remove(tmp_name);
	return ok;
}

template <typename NodeT>
void tkt_graph<NodeT>::resolve_connections()
{
	for (NodeT* node : this->items)
	{
		node->for_each_port(
			[](reflect::input_type*) {},
			[&](reflect::output_type* out)
			{
				//entries that don't resolve are dropped, so output_uids / output_member
				//stay parallel with dest_inputs (disconnect_port relies on it)
				std::vector<irr::u64> kept_uids;
				std::vector<std::string> kept_members;

				size_t n = std::min(out->output_uids.size(), out->output_member.size());
				for (size_t i = 0; i < n; i++)
				{
					NodeT* node2 = this->find(out->output_uids[i]);
					if (!node2)
					{
						std::cout << "could not find " << out->output_uids[i] << "\n";
						continue;
					}

					reflect::input_type* in = node2->get_input_by_name(out->output_member[i]);
					if (!in)
					{
						std::cout << "could not find " << out->output_member[i] << "\n";
						continue;
					}

					if (in->src_output)
					{
						std::cout << "input " << out->output_member[i] << " has more than one source, keeping the first\n";
						continue;
					}

					out->dest_inputs.push_back(in);
					in->src_output = out;

					kept_uids.push_back(out->output_uids[i]);
					kept_members.push_back(out->output_member[i]);
				}

				out->output_uids = kept_uids;
				out->output_member = kept_members;
			});
	}
}

template <typename NodeT>
bool tkt_graph<NodeT>::contains(const tkt_graph_node* node) const
{
	if (!node)
		return false;
	for (const tkt_owned<NodeT>& ref : this->items)
		if (ref.X == node)
			return true;
	return false;
}

template <typename NodeT>
const char* tkt_graph<NodeT>::check_connection(reflect::output_type* out, reflect::input_type* in)
{
	if (!out || !in)
		return "missing port";

	if (!contains(out->owner) || !contains(in->owner))
		return "node is not in this graph";

	if (out->owner == in->owner)
		return "can't connect a node to itself";

	if (!out->port_type() || !in->port_type())
		return "port has no type";

	if (out->port_type() != in->port_type() && !can_bridge(out, in))
		return "port types don't match";

	//in's node is upstream of out's: out -> in would close a loop
	if (!allows_cycles() && tkt_graph_reaches(in->owner, out->owner))
		return "connection would make a cycle";

	return NULL;
}

template <typename NodeT>
bool tkt_graph<NodeT>::connect(reflect::output_type* out, reflect::input_type* in)
{
	if (const char* reason = check_connection(out, in))
	{
		std::cout << "can't connect: " << reason << "\n";
		return false;
	}

	if (in->src_output == out)
		return true;

	//drop the old source through disconnect() so a transition node it used goes too
	disconnect(in);

	if (out->port_type() == in->port_type())
		return reflect::connect_ports(out, in);

	NodeT* link = make_transition_node(out, in);
	if (!link)
		return false;

	this->add(link);

	reflect::input_type* link_in = link->get_input0();
	reflect::output_type* link_out = link->get_output0();

	if (!reflect::connect_ports(out, link_in) || !reflect::connect_ports(link_out, in))
	{
		std::cout << "can't connect: transition node didn't fit\n";
		this->remove(link); //onItemRemoved disconnects whatever did connect
		return false;
	}

	return true;
}

template <typename NodeT>
void tkt_graph<NodeT>::disconnect(reflect::input_type* in)
{
	if (!in || !in->src_output)
		return;

	reflect::output_type* src_out = in->src_output;
	NodeT* src = node_of(src_out);

	reflect::disconnect_port(in);

	//a transition node feeding nothing has no purpose
	if (is_transition_node(src) && src_out->dest_inputs.empty() && contains(src))
		this->remove(src);
}

template <typename NodeT>
void tkt_graph<NodeT>::disconnect_output(reflect::output_type* out)
{
	if (!out)
		return;

	//copy: disconnecting edits dest_inputs
	std::vector<reflect::input_type*> dests = out->dest_inputs;

	for (reflect::input_type* in : dests)
	{
		if (is_transition_node(in->owner) && contains(in->owner))
			this->remove(node_of(in)); //onItemRemoved disconnects both of its sides
		else
			reflect::disconnect_port(in);
	}
}

template <typename NodeT>
void tkt_graph<NodeT>::disconnect_all(NodeT* node)
{
	if (!node)
		return;

	node->for_each_port(
		[](reflect::input_type* in) { reflect::disconnect_port(in); },
		[](reflect::output_type* out) { reflect::disconnect_output(out); });
}

template <typename NodeT>
bool tkt_graph<NodeT>::remove_node(NodeT* node)
{
	if (!contains(node))
		return false;

	//transition nodes next to node: they only exist to bridge to / from it
	std::vector<NodeT*> links;
	node->for_each_port(
		[&](reflect::input_type* in) {
			if (in->src_output && is_transition_node(in->src_output->owner))
				links.push_back(node_of(in->src_output));
		},
		[&](reflect::output_type* out) {
			for (reflect::input_type* in : out->dest_inputs)
				if (is_transition_node(in->owner))
					links.push_back(node_of(in));
		});

	this->remove(node); //onItemRemoved disconnects it

	//removed one at a time, after node: remove() can't be re-entered from onItemRemoved.
	//A link that still has both sides connected bridges something else, so it stays
	for (NodeT* link : links)
	{
		if (!contains(link))
			continue;

		reflect::input_type* link_in = link->get_input0();
		reflect::output_type* link_out = link->get_output0();

		if (!link_in || !link_out || !link_in->src_output || link_out->dest_inputs.empty())
			this->remove(link);
	}

	return true;
}

template <typename NodeT>
void tkt_graph<NodeT>::downstream_inputs(reflect::output_type* out, std::vector<reflect::input_type*>& dests)
{
	if (!out)
		return;

	for (reflect::input_type* in : out->dest_inputs)
	{
		if (is_transition_node(in->owner))
			downstream_inputs(in->owner->get_output0(), dests);
		else
			dests.push_back(in);
	}
}

template <typename NodeT>
reflect::output_type* tkt_graph<NodeT>::upstream_output(reflect::input_type* in)
{
	if (!in || !in->src_output)
		return NULL;

	reflect::output_type* out = in->src_output;
	if (is_transition_node(out->owner))
		return upstream_output(out->owner->get_input0());

	return out;
}

template <typename NodeT>
bool tkt_graph<NodeT>::insert_after(reflect::output_type* out, NodeT* node)
{
	if (!out || !node)
		return false;

	this->add(node);

	reflect::input_type* node_in = node->get_input0();
	reflect::output_type* node_out = node->get_output0();

	//before connecting node_in, which would otherwise show up as a destination
	std::vector<reflect::input_type*> dests;
	downstream_inputs(out, dests);

	if (!node_in || !node_out || !connect(out, node_in))
	{
		remove_node(node);
		return false;
	}

	//each connect drops the destination's old path from out (and its transition node)
	for (reflect::input_type* in : dests)
		connect(node_out, in);

	return true;
}

template <typename NodeT>
bool tkt_graph<NodeT>::splice_out(NodeT* node)
{
	if (!contains(node))
		return false;

	reflect::input_type* node_in = node->get_input0();
	reflect::output_type* node_out = node->get_output0();
	if (!node_in || !node_out)
		return false;

	reflect::output_type* src = upstream_output(node_in);

	std::vector<reflect::input_type*> dests;
	downstream_inputs(node_out, dests);

	if (src)
		for (reflect::input_type* in : dests)
			connect(src, in);

	//also drops the transition nodes that were bridging to / from node
	return remove_node(node);
}

#endif
