#pragma once
#ifndef _TKT_GRAPH_PRESENTER_H_
#define _TKT_GRAPH_PRESENTER_H_

#include <vector>
#include <string>
#include "tkt_graph.h"

//================================================================
// tkt_graph_presenter
//
// What a graph editor view shows of a graph, and the edits it's allowed to
// make. There's no GUI code here: a view (e.g. Light_System_Base) asks the
// presenter which nodes / ports / wires to draw, and sends edits back
// through it, so it never touches the graph's internals directly.
//
// Each graph kind gets its own presenter (Vulkan_Workflow_Presenter in
// vkModules.h). The defaults are driven by reflection:
//   - transition nodes (GRAPH_FLAG_TRANSITION_NODE) are hidden, and wires
//     are drawn straight through them
//   - so are internal nodes (GRAPH_FLAG_INTERNAL), which only belong in run copies
//   - every port of a visible node is shown, except system ports
//     (REFLECT_SYSTEM_PORT), which the graph's host connects itself
//   - labels are the type / member aliases
//   - the add-node menu lists every type that isn't a transition or internal
//     node; GRAPH_FLAG_NO_ADD types are listed but can't be added. Creating a
//     node is up to the graph kind (add_node)
//
class tkt_graph_presenter
{
public:
	//a wire between two visible ports (the actual connection may run through hidden nodes)
	struct edge
	{
		reflect::output_type* out;
		reflect::input_type* in;
	};

	virtual ~tkt_graph_presenter() {}

	virtual bool has_graph() const = 0;

	//every node in the graph, hidden ones included, in graph order
	virtual void get_nodes(std::vector<tkt_graph_node*>& nodes) = 0;

	//==========================================
	// Display
	//

	virtual bool node_visible(tkt_graph_node* node) { return node && !node->is_transition_node() && !node->is_internal_node(); }

	//only asked about ports (is_input_member / is_output_member) of visible nodes.
	//System ports are connected by the graph's host at run time, so there's nothing to edit;
	//a presenter for a host with several possible sources would show them
	virtual bool port_visible(tkt_graph_node* /*node*/, const reflect::Member& m) { return !(m.flags & FLAG_SYSTEM_PORT); }

	virtual std::string node_label(tkt_graph_node* node)
	{
		reflect::TypeDescriptor_Struct* tD = node->GetDynamicReflection();
		return tD->alias ? tD->alias : tD->name;
	}

	virtual std::string port_label(tkt_graph_node* /*node*/, const reflect::Member& m)
	{
		return m.alias ? m.alias : m.name;
	}

	//the visible nodes, in graph order
	void get_visible_nodes(std::vector<tkt_graph_node*>& nodes)
	{
		std::vector<tkt_graph_node*> all;
		get_nodes(all);
		for (tkt_graph_node* node : all)
			if (node_visible(node))
				nodes.push_back(node);
	}

	//calls f(input_type*, const Member&) / g(output_type*, const Member&) for each visible port
	//of node, in member order
	template <typename IN_F, typename OUT_F>
	void for_each_visible_port(tkt_graph_node* node, IN_F f, OUT_F g)
	{
		reflect::TypeDescriptor_Struct* tD = node->GetDynamicReflection();
		for (reflect::Member& m : tD->members)
		{
			if (reflect::is_input_member(m))
			{
				if (port_visible(node, m))
					f((reflect::input_type*)m.get(node), m);
			}
			else if (reflect::is_output_member(m))
			{
				if (port_visible(node, m))
					g((reflect::output_type*)m.get(node), m);
			}
		}
	}

	//true if port (one of node's port members) is shown
	bool is_port_visible(tkt_graph_node* node, const void* port)
	{
		if (!node || !node_visible(node))
			return false;

		reflect::TypeDescriptor_Struct* tD = node->GetDynamicReflection();
		for (reflect::Member& m : tD->members)
		{
			if ((const char*)node + m.offset == (const char*)port)
				return port_visible(node, m);
		}
		return false;
	}

	//The wires to draw. A connection into a hidden node is followed through it, out of all its
	//outputs, to the visible inputs at the far end. Connections to or from hidden ports aren't drawn.
	virtual void get_visible_edges(std::vector<edge>& edges)
	{
		std::vector<tkt_graph_node*> visible;
		get_visible_nodes(visible);

		for (tkt_graph_node* node : visible)
		{
			for_each_visible_port(node,
				[](reflect::input_type*, const reflect::Member&) {},
				[&](reflect::output_type* out, const reflect::Member&)
				{
					std::vector<tkt_graph_node*> passed; //hidden nodes already followed from out
					follow_output(out, out, edges, passed);
				});
		}
	}

	//==========================================
	// Editing (the ports are ones this presenter shows)
	//

	//NULL if out -> in is allowed, otherwise the reason it isn't
	virtual const char* check_connection(reflect::output_type* out, reflect::input_type* in) = 0;
	virtual bool connect(reflect::output_type* out, reflect::input_type* in) = 0;
	virtual void disconnect(reflect::input_type* in) = 0;
	virtual void disconnect_output(reflect::output_type* out) = 0;

	//==========================================
	// Adding nodes (for an add-node menu)
	//

	//every node type of this graph kind, including ones that aren't listed / can't be added
	virtual void get_node_types(std::vector<reflect::TypeDescriptor_Struct*>& /*types*/) {}

	//shown in the menu at all: not transition or internal nodes, which never belong in an edited graph
	virtual bool node_type_listed(reflect::TypeDescriptor_Struct* type)
	{
		return type && !(graph_flags(type) & (GRAPH_FLAG_TRANSITION_NODE | GRAPH_FLAG_INTERNAL));
	}

	//listed and selectable (GRAPH_FLAG_NO_ADD types are listed greyed out, e.g. as a heading for their subtypes)
	virtual bool can_add_node_type(reflect::TypeDescriptor_Struct* type)
	{
		return node_type_listed(type) && !(graph_flags(type) & GRAPH_FLAG_NO_ADD);
	}

	//creates a node of type at pos and selects it; NULL if this graph kind can't create it
	virtual tkt_graph_node* add_node(reflect::TypeDescriptor_Struct* /*type*/, reflect::vector2i /*pos*/) { return NULL; }

	//type is one of get_node_types
	static int graph_flags(reflect::TypeDescriptor_Struct* type)
	{
		return static_cast<reflect::TypeDescriptor_GraphNode_Struct*>(type)->flags;
	}

	//==========================================
	// Removing nodes
	//

	//only nodes the view shows; the graph cleans up hidden ones along with their neighbours
	virtual bool can_remove_node(tkt_graph_node* node) { return node_visible(node); }

	//removes and deletes node (dropping it from the selection); false if it can't be removed
	virtual bool remove_node(tkt_graph_node* /*node*/) { return false; }

	//==========================================
	// Selection
	//

	virtual bool is_selected(tkt_graph_node* node) = 0;
	virtual void select(tkt_graph_node* node, bool shift_toggle) = 0;
	virtual void clear_selection() = 0;
	virtual void get_selected_nodes(std::vector<tkt_graph_node*>& nodes) = 0;

	//the view moved node (drag finished)
	virtual void node_moved(tkt_graph_node* /*node*/) {}

protected:
	//adds an edge from visible_out to every visible input reached from out, passing through hidden nodes
	void follow_output(reflect::output_type* visible_out, reflect::output_type* out, std::vector<edge>& edges, std::vector<tkt_graph_node*>& passed)
	{
		for (reflect::input_type* in : out->dest_inputs)
		{
			tkt_graph_node* dst = in->owner;
			if (!dst)
				continue;

			if (node_visible(dst))
			{
				if (is_port_visible(dst, in))
					edges.push_back(edge{ visible_out, in });
				continue;
			}

			//hidden: carry on out the other side (once per node, in case the graph has cycles)
			if (std::find(passed.begin(), passed.end(), dst) != passed.end())
				continue;
			passed.push_back(dst);

			dst->for_each_port(
				[](reflect::input_type*) {},
				[&](reflect::output_type* out2) { follow_output(visible_out, out2, edges, passed); });
		}
	}
};

//================================================================
// tkt_graph_presenter_for<NodeT>
//
// Presents a tkt_graph<NodeT>: edits go through tkt_graph's checked editing
// functions, selection through its tkt_set. Graph kinds derive from this to
// change what's shown.
//
template <typename NodeT>
class tkt_graph_presenter_for : public tkt_graph_presenter
{
public:
	void set_graph(tkt_graph<NodeT>* g) { graph = g; }
	tkt_graph<NodeT>* get_graph() const { return graph; }

	bool has_graph() const override { return graph != NULL; }

	void get_nodes(std::vector<tkt_graph_node*>& nodes) override
	{
		if (!graph)
			return;
		for (NodeT* node : graph->items)
			nodes.push_back(node);
	}

	const char* check_connection(reflect::output_type* out, reflect::input_type* in) override
	{
		return graph ? graph->check_connection(out, in) : "no graph";
	}

	bool connect(reflect::output_type* out, reflect::input_type* in) override
	{
		return graph && graph->connect(out, in);
	}

	void disconnect(reflect::input_type* in) override
	{
		if (graph)
			graph->disconnect(in);
	}

	void disconnect_output(reflect::output_type* out) override
	{
		if (graph)
			graph->disconnect_output(out);
	}

	bool is_selected(tkt_graph_node* node) override
	{
		if (!graph || !node)
			return false;
		for (NodeT* sel : graph->getSelected())
			if (sel == node)
				return true;
		return false;
	}

	void select(tkt_graph_node* node, bool shift_toggle) override
	{
		if (!graph || !graph->contains(node))
			return;

		NodeT* n = static_cast<NodeT*>(node);
		if (shift_toggle)
			graph->setSelected_ShiftAdd(n);
		else
			graph->setSelected(std::vector<NodeT*>{ n });
	}

	void clear_selection() override
	{
		if (graph)
			graph->setSelected(std::vector<NodeT*>{});
	}

	void get_selected_nodes(std::vector<tkt_graph_node*>& nodes) override
	{
		if (!graph)
			return;
		for (NodeT* sel : graph->getSelected())
			nodes.push_back(sel);
	}

	//tkt_graph::remove_node also removes transition nodes that only served node
	bool remove_node(tkt_graph_node* node) override
	{
		return graph && graph->contains(node) && can_remove_node(node)
			&& graph->remove_node(static_cast<NodeT*>(node));
	}

	//a selected node's pos is shown in the properties panel, so it has to re-read it
	void node_moved(tkt_graph_node* node) override
	{
		if (graph && is_selected(node))
			graph->notifyItemsChanged();
	}

protected:
	tkt_graph<NodeT>* graph = NULL; //not owned
};

#endif
