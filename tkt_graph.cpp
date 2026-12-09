#include "tkt_graph.h"
#include "utils.h"
#include <cstring>

using namespace irr;

//ports are graph wiring, edited in the node graph: editing their uids in a form
//would leave the live connections (dest_inputs / src_output) out of step
REFLECT_STRUCT3_BEGIN(reflect::input_type)
	HIDE_IN_FORMS()
REFLECT_STRUCT3_END()

REFLECT_STRUCT3_BEGIN(reflect::output_type)
	HIDE_IN_FORMS()
REFLECT_STRUCT3_END()

namespace reflect
{
	static bool inherits_from(const Member& m, const TypeDescriptor_Struct* base)
	{
		const TypeDescriptor_Struct* st = dynamic_cast<const TypeDescriptor_Struct*>(m.type);
		for (const TypeDescriptor_Struct* t = st ? st->inherited_type : NULL; t != NULL; t = t->inherited_type)
			if (t == base)
				return true;
		return false;
	}

	bool is_input_member(const Member& m)
	{
		return inherits_from(m, &input_type::Reflection);
	}

	bool is_output_member(const Member& m)
	{
		return inherits_from(m, &output_type::Reflection);
	}

	//name of the member of node that lives at port, or NULL
	static const char* port_member_name(tkt_graph_node* node, const void* port)
	{
		TypeDescriptor_Struct* tD = node->GetDynamicReflection();
		for (Member& m : tD->members)
		{
			if ((char*)node + m.offset == (const char*)port)
				return m.name;
		}
		return NULL;
	}

	bool connect_ports(output_type* out, input_type* in)
	{
		if (!out || !in || !out->owner || !in->owner)
			return false;

		if (out->owner == in->owner)
			return false;

		if (out->port_type() != in->port_type())
			return false;

		if (in->src_output == out)
			return true; //already connected

		//both names before changing anything, so a failed lookup leaves both ports as they were
		const char* out_name = port_member_name(out->owner, out);
		const char* in_name = port_member_name(in->owner, in);

		if (!out_name || !in_name)
			return false;

		disconnect_port(in);

		in->src_output = out;
		in->input_uid = out->owner->m_uid;
		in->input_member = out_name;

		out->dest_inputs.push_back(in);
		out->output_uids.push_back(in->owner->m_uid);
		out->output_member.push_back(in_name);

		return true;
	}

	void disconnect_port(input_type* in)
	{
		if (!in)
			return;

		output_type* out = in->src_output;

		if (out)
		{
			for (size_t k = 0; k < out->dest_inputs.size(); k++)
			{
				if (out->dest_inputs[k] != in)
					continue;

				out->dest_inputs.erase(out->dest_inputs.begin() + k);

				//kept parallel with dest_inputs (resolve_connections prunes entries it can't resolve)
				if (k < out->output_uids.size())
					out->output_uids.erase(out->output_uids.begin() + k);
				if (k < out->output_member.size())
					out->output_member.erase(out->output_member.begin() + k);
				break;
			}
		}

		in->src_output = NULL;
		in->input_uid = 0;
		in->input_member.clear();
	}

	void disconnect_output(output_type* out)
	{
		if (!out)
			return;

		while (!out->dest_inputs.empty())
		{
			input_type* in = out->dest_inputs.back();

			if (in->src_output == out)
				disconnect_port(in); //erases it from dest_inputs
			else
				out->dest_inputs.pop_back(); //stale entry: don't touch in's real connection
		}

		//anything left over didn't resolve to a live input
		out->output_uids.clear();
		out->output_member.clear();
	}

	//========================================================================================
	// TypeDescriptor_GraphNode_Struct
	//

	bool TypeDescriptor_GraphNode_Struct::load_settings_blocks = true;

	input_type* TypeDescriptor_GraphNode_Struct::get_input0(void* obj)
	{
		for (Member& m : members)
			if (is_input_member(m))
				return (input_type*)m.get(obj);
		return nullptr;
	}

	output_type* TypeDescriptor_GraphNode_Struct::get_output0(void* obj)
	{
		for (Member& m : members)
			if (is_output_member(m))
				return (output_type*)m.get(obj);
		return nullptr;
	}

	void TypeDescriptor_GraphNode_Struct::serialize(std::ofstream& f, const void* obj)
	{
		//everything but settings, in order (the original format)
		u32 n_settings = 0;
		for (const Member& m : members)
		{
			if (m.flags & FLAG_GRAPH_SETTING)
				n_settings++;
			else
				m.type->serialize(f, (char*)obj + m.offset);
		}

		//settings: count, then (name\0, u32 byte length, value)
		f.write((char*)&n_settings, sizeof(u32));

		for (const Member& m : members)
		{
			if (!(m.flags & FLAG_GRAPH_SETTING))
				continue;

			f << m.name << '\0';

			u32 len = 0;
			std::streampos len_pos = f.tellp();
			f.write((char*)&len, sizeof(u32));

			std::streampos start = f.tellp();
			m.type->serialize(f, (char*)obj + m.offset);
			std::streampos end = f.tellp();

			len = (u32)(end - start);
			f.seekp(len_pos);
			f.write((char*)&len, sizeof(u32));
			f.seekp(end);
		}
	}

	void TypeDescriptor_GraphNode_Struct::deserialize(std::ifstream& f, void* obj)
	{
		for (const Member& m : members)
		{
			if (!(m.flags & FLAG_GRAPH_SETTING))
				m.type->deserialize(f, (char*)obj + m.offset);
		}

		//older files have no settings: they keep the defaults the constructor set
		if (!load_settings_blocks)
			return;

		u32 n_settings = 0;
		f.read((char*)&n_settings, sizeof(u32));

		for (u32 i = 0; i < n_settings && f.good(); i++)
		{
			std::string setting_name;
			std::getline(f, setting_name, '\0');

			u32 len = 0;
			f.read((char*)&len, sizeof(u32));
			std::streampos end = f.tellg() + (std::streamoff)len;

			const Member* found = NULL;
			for (const Member& m : members)
			{
				if ((m.flags & FLAG_GRAPH_SETTING) && setting_name == m.name)
				{
					found = &m;
					break;
				}
			}

			if (!found)
				std::cout << name << ": skipping unknown saved setting " << setting_name << "\n";
			else
			{
				found->type->deserialize(f, (char*)obj + found->offset);

				if (f.tellg() != end)
					std::cout << name << ": saved setting " << setting_name << " didn't match its type's size (type changed?)\n";
			}

			//always resync on the recorded length, whatever was (or wasn't) read
			f.seekg(end);
		}
	}
}

//================================================================
// tkt_graph_node
//

tkt_graph_node::tkt_graph_node()
{
	m_uid = random_number();
}

void tkt_graph_node::set_port_owners()
{
	for_each_port(
		[this](reflect::input_type* in) { in->owner = this; },
		[this](reflect::output_type* out) { out->owner = this; });
}

reflect::input_type* tkt_graph_node::get_input_by_name(const std::string& name)
{
	reflect::TypeDescriptor_Struct* tD = GetDynamicReflection();

	for (reflect::Member& m : tD->members)
	{
		if (reflect::is_input_member(m) && name == m.name)
			return (reflect::input_type*)m.get(this);
	}
	return NULL;
}

reflect::output_type* tkt_graph_node::get_output_by_name(const std::string& name)
{
	reflect::TypeDescriptor_Struct* tD = GetDynamicReflection();

	for (reflect::Member& m : tD->members)
	{
		if (reflect::is_output_member(m) && name == m.name)
			return (reflect::output_type*)m.get(this);
	}
	return NULL;
}

reflect::input_type* tkt_graph_node::get_input0()
{
	reflect::TypeDescriptor_GraphNode_Struct* tD = dynamic_cast<reflect::TypeDescriptor_GraphNode_Struct*>(GetDynamicReflection());
	return tD ? tD->get_input0(this) : NULL;
}

reflect::output_type* tkt_graph_node::get_output0()
{
	reflect::TypeDescriptor_GraphNode_Struct* tD = dynamic_cast<reflect::TypeDescriptor_GraphNode_Struct*>(GetDynamicReflection());
	return tD ? tD->get_output0(this) : NULL;
}

bool tkt_graph_node::is_transition_node()
{
	reflect::TypeDescriptor_GraphNode_Struct* tD = dynamic_cast<reflect::TypeDescriptor_GraphNode_Struct*>(GetDynamicReflection());
	return tD && (tD->flags & GRAPH_FLAG_TRANSITION_NODE) != 0;
}

bool tkt_graph_node::is_internal_node()
{
	reflect::TypeDescriptor_GraphNode_Struct* tD = dynamic_cast<reflect::TypeDescriptor_GraphNode_Struct*>(GetDynamicReflection());
	return tD && (tD->flags & GRAPH_FLAG_INTERNAL) != 0;
}

bool tkt_graph_reaches(tkt_graph_node* from, tkt_graph_node* to)
{
	std::vector<tkt_graph_node*> stack{ from };
	std::vector<tkt_graph_node*> visited;

	while (!stack.empty())
	{
		tkt_graph_node* node = stack.back();
		stack.pop_back();

		if (node == to)
			return true;
		if (std::find(visited.begin(), visited.end(), node) != visited.end())
			continue;
		visited.push_back(node);

		node->for_each_port(
			[](reflect::input_type*) {},
			[&](reflect::output_type* out) {
				for (reflect::input_type* in : out->dest_inputs)
					if (in->owner)
						stack.push_back(in->owner);
			});
	}
	return false;
}
