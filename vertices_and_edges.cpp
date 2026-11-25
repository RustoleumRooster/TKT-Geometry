#include <irrlicht.h>
#include <iostream>
#include "csg_classes.h"
#include "tolerances.h"
#include "BVH.h"

using namespace irr;

void sort_inline_vertices(polyfold& pf)
{
    if (pf.vertices.size() < 3) return;
    std::vector<poly_vert> rvec;

    f32 d = 0;
    int res = -1;
    for (int i = 0; i < pf.vertices.size(); i++)
        for (int j = i + 1; j < pf.vertices.size(); j++)
        {
            core::vector3df r = pf.vertices[i].V - pf.vertices[j].V;
            if (r.getLength() > d)
            {
                res = i;
                d = r.getLength();
            }
        }
    core::vector3df origin = pf.vertices[res].V;
    d = 0;
    f32 sofar = -10;
    res = -1;
    for (int i = 0; i < pf.vertices.size(); i++)
    {
        d = 0xFFFF;
        for (int j = 0; j < pf.vertices.size(); j++)
        {
            core::vector3df r = pf.vertices[j].V - origin;
            if (r.getLength() > sofar && r.getLength() < d)
            {
                res = j;
                d = r.getLength();
            }
        }
        rvec.push_back(pf.vertices[res]);
        sofar = d;
    }
    pf.vertices = rvec;
}

int polyfold::classify_point_edge(int edge, core::vector3df v0, core::vector3df v1)
{
    bool bIsBehindConvex = true;
    bool bIsFrontConvex = false;
    bool bIsFrontConcave = true;
    bool bIsBehindConcave = false;

    if (this->edge_classification(edge) == TOP_CONVEX)
    {
        for (int f_i = 0; f_i < this->faces.size(); f_i++)
        {
            for (int e_i : this->faces[f_i].edges)
            {
                if (e_i == edge && this->classify_point_face(f_i, v1) != TOP_BEHIND)
                    bIsBehindConvex = false;
                if (e_i == edge && this->classify_point_face(f_i, v1) == TOP_FRONT)
                {
                    bIsFrontConvex = true;
                }
            }
        }
        if (bIsBehindConvex)
            return TOP_BEHIND;
        else if (bIsFrontConvex)
            return TOP_FRONT;
        else return TOP_UNDEF;
    }
    else if (this->edge_classification(edge) == TOP_CONCAVE)
    {
        for (int f_i = 0; f_i < this->faces.size(); f_i++)
        {
            for (int e_i : this->faces[f_i].edges)
            {
                if (e_i == edge && this->classify_point_face(f_i, v1) != TOP_FRONT)
                    bIsFrontConcave = false;
                if (e_i == edge && this->classify_point_face(f_i, v1) == TOP_BEHIND)
                    bIsBehindConcave = true;
            }
        }
        if (bIsBehindConcave)
            return TOP_BEHIND;
        else if (bIsFrontConcave)
            return TOP_FRONT;
        else return TOP_UNDEF;
    }

    return TOP_UNDEF;
}


int polyfold::classify_point_face(int f_i, core::vector3df v)
{
    core::plane3df plane = core::plane3df(this->faces[f_i].m_center, this->faces[f_i].m_normal);

    if (plane.getDistanceTo(v) > POINT_IS_COPLANAR_DIST)
        return TOP_FRONT;
    else if (plane.getDistanceTo(v) < -POINT_IS_COPLANAR_DIST)
        return TOP_BEHIND;
    else return TOP_UNDEF;
}

bool use_cone_classification = true;

// Classifies the direction v0 -> v1 against the faces which meet at v0, for points where convex and
// concave edges meet (or more than two faces share an edge).
//
// Close to v0 the faces form a cone, and only directions matter. Take the arc from the direction d to a
// direction u which lies in one of the faces: the first face it crosses is the one that d looks at,
// and the side of that face which d is on is the answer. Arcs which pass too close to the border of a face
// are rejected, and the rest vote.
int polyfold::classify_point_cone(core::vector3df v0, core::vector3df v1) const
{
    const f32 IN_PLANE = 0.0001f;   //dot product with a normal
    const f32 BORDER = 0.1f;        //radians
    const f32 SAME_CROSSING = 0.02f;
    const int N_SAMPLES = 16;

    struct cone_face
    {
        int f_i;
        core::vector3df n;
        std::vector<core::vector3df> edge_dirs;
    };

    struct crossing
    {
        f32 t;
        f32 a;
    };

    core::vector3df d = v1 - v0;
    d.normalize();

    if (d.getLengthSQ() < 0.5f)
        return TOP_UNDEF;

    std::vector<cone_face> cone;
    f32 shortest = 8.0f;

    auto add_edge_at_v0 = [&](const poly_edge& e, std::vector<core::vector3df>& dirs) -> bool
    {
        if (e.topo_group == -1)
            return false;

        const core::vector3df ends[2] = { this->vertices[e.v0].V, this->vertices[e.v1].V };

        if ((core::line3df(ends[0], ends[1]).getClosestPoint(v0) - v0).getLength() >= POINT_IS_COLINEAR_DIST)
            return false;

        for (const core::vector3df& end : ends)
        {
            core::vector3df r = end - v0;
            f32 len = r.getLength();

            if (len > POINT_IS_COLINEAR_DIST)
            {
                shortest = core::min_(shortest, len);
                r /= len;
                dirs.push_back(r);
            }
        }
        return true;
    };

    for (int f_i = 0; f_i < (int)this->faces.size(); f_i++)
    {
        const poly_face& f = this->faces[f_i];

        if (fabsf(core::plane3df(f.m_center, f.m_normal).getDistanceTo(v0)) > 2 * POINT_IS_COPLANAR_DIST)
            continue;

        cone_face cf;
        cf.f_i = f_i;
        cf.n = f.m_normal;
        cf.n.normalize();

        bool touches = false;

        for (int e_i : f.edges)
            if (add_edge_at_v0(this->edges[e_i], cf.edge_dirs))
                touches = true;

        if (touches || this->is_point_on_face(f_i, v0))
            cone.push_back(cf);
    }

    //how far from v0 to look: less than the local edges, but more than the tolerances of is_point_on_face
    const f32 radius = core::clamp(shortest * 0.25f, 0.25f, 2.0f);

    //v is perpendicular to n
    auto rotate = [](const core::vector3df& v, const core::vector3df& n, f32 angle) -> core::vector3df
    {
        return v * cosf(angle) + n.crossProduct(v) * sinf(angle);
    };

    //1 if the face extends in this direction, 0 if not, -1 if too close to call
    auto direction_in_face = [&](const cone_face& cf, core::vector3df u) -> int
    {
        u -= cf.n * cf.n.dotProduct(u);
        u.normalize();

        bool in = this->is_point_on_face(cf.f_i, v0 + u * radius);

        if (this->is_point_on_face(cf.f_i, v0 + rotate(u, cf.n, BORDER) * radius) != in ||
            this->is_point_on_face(cf.f_i, v0 + rotate(u, cf.n, -BORDER) * radius) != in)
            return -1;

        return in ? 1 : 0;
    };

    f32 front = 0;
    f32 behind = 0;

    for (const cone_face& cf : cone)
    {
        //d is in the plane of this face, an arc to it says nothing
        if (fabsf(cf.n.dotProduct(d)) < IN_PLANE)
            continue;

        std::vector<core::vector3df> targets;

        core::vector3df axis = fabsf(cf.n.Y) < 0.9f ? core::vector3df(0, 1, 0) : core::vector3df(1, 0, 0);
        axis = axis.crossProduct(cf.n);
        axis.normalize();

        for (int i = 0; i < N_SAMPLES; i++)
            targets.push_back(rotate(axis, cf.n, (i + 0.37f) * 2.0f * core::PI / N_SAMPLES));

        //narrow corners can fall between the samples
        for (core::vector3df e : cf.edge_dirs)
        {
            e -= cf.n * cf.n.dotProduct(e);
            e.normalize();
            targets.push_back(rotate(e, cf.n, BORDER * 2));
            targets.push_back(rotate(e, cf.n, -BORDER * 2));
        }

        for (const core::vector3df& u : targets)
        {
            //the arc is not well defined when they are opposite
            if (d.dotProduct(u) < -0.95f || direction_in_face(cf, u) != 1)
                continue;

            //start with the face of u itself, at the end of the arc
            crossing first;
            first.t = 1.0f;
            first.a = cf.n.dotProduct(d);

            std::vector<crossing> crossings;
            crossings.push_back(first);

            bool ok = true;

            for (const cone_face& cg : cone)
            {
                if (cg.f_i == cf.f_i)
                    continue;

                const f32 a = cg.n.dotProduct(d);
                const f32 b = cg.n.dotProduct(u);

                if (fabsf(a) < IN_PLANE)
                {
                    //only a problem if d lies in the face
                    if (direction_in_face(cg, d) != 0)
                        ok = false;
                    continue;
                }

                core::vector3df c;
                crossing cr;
                cr.a = a;

                if (fabsf(b) < IN_PLANE)
                {
                    c = u;
                    cr.t = 1.0f;
                }
                else if (a * b < 0)
                {
                    c = d * fabsf(b) + u * fabsf(a);
                    cr.t = fabsf(a) / (fabsf(a) + fabsf(b));
                }
                else
                    continue;

                int in = direction_in_face(cg, c);

                if (in == -1)
                {
                    ok = false;
                    break;
                }

                if (in == 1)
                {
                    crossings.push_back(cr);

                    if (cr.t < first.t)
                        first = cr;
                }
            }

            //faces crossed at the same place have to agree
            for (const crossing& cr : crossings)
                if (cr.t - first.t < SAME_CROSSING && cr.a * first.a < 0)
                    ok = false;

            if (!ok)
                continue;

            if (first.a > 0)
                front += first.a;
            else
                behind -= first.a;
        }
    }

    if (front == 0 && behind == 0)
        return TOP_UNDEF;

    return front > behind ? TOP_FRONT : TOP_BEHIND;
}

int polyfold::classify_point(int face_i, core::vector3df v0, core::vector3df v1, LineHolder& graph)
{
    int RES = TOP_UNDEF;

    std::vector<int> convex_edges;
    std::vector<int> concave_edges;
    std::vector<int> undef_edges;

    int v_i = this->find_point(v0);

    if (v_i != -1)
    {
        for (int e_i = 0; e_i < this->edges.size(); e_i++)
        {
            if (this->edges[e_i].topo_group != -1 && (this->edges[e_i].v0 == v_i || this->edges[e_i].v1 == v_i))
            {
                if (this->edge_classification(e_i) == EDGE_CONVEX)
                    convex_edges.push_back(e_i);
                else if (this->edge_classification(e_i) == EDGE_CONCAVE)
                    concave_edges.push_back(e_i);
                else if (this->edge_classification(e_i) == EDGE_COMPLEX)
                {
                    undef_edges.push_back(e_i);
                }
            }
        }
    }
    else
    {
        for (int e_i = 0; e_i < this->edges.size(); e_i++)
        {
            if (this->edges[e_i].topo_group != -1 && this->point_is_on_edge(e_i, v0))
            {
                if (this->edge_classification(e_i) == EDGE_CONVEX)
                    convex_edges.push_back(e_i);
                else if (this->edge_classification(e_i) == EDGE_CONCAVE)
                    concave_edges.push_back(e_i);
                else if (this->edge_classification(e_i) == EDGE_COMPLEX)
                {
                    undef_edges.push_back(e_i);
                }
            }
        }
    }

    if (convex_edges.size() == 0 && concave_edges.size() == 0 && undef_edges.size() == 0)
    {
        return this->classify_point_face(face_i, v1);
    }
    else if (undef_edges.size() > 0 || (convex_edges.size() > 0 && concave_edges.size() > 0))
    {
        //COMPLEX POINT / EDGE
        graph.points.push_back(v0);

        if (use_cone_classification)
        {
            RES = this->classify_point_cone(v0, v1);

            if (RES != TOP_UNDEF)
                return RES;
        }

        //the original method, with probes at fixed offsets. Now only used when the above has no answer
        std::vector<int> nfaces;
        std::vector<int> mfaces;
        std::vector<int> medges;

        for (int e_i : undef_edges)
            medges.push_back(e_i);
        for (int e_i : concave_edges)
            medges.push_back(e_i);
        for (int e_i : convex_edges)
            medges.push_back(e_i);

        for (int f_i = 0; f_i < this->faces.size(); f_i++)
        {
            for (int e_i : this->faces[f_i].edges)
            {
                for (int e_j : undef_edges)
                    if (e_i == e_j)
                        nfaces.push_back(f_i);
                for (int e_j : concave_edges)
                    if (e_i == e_j)
                        nfaces.push_back(f_i);
                for (int e_j : convex_edges)
                    if (e_i == e_j)
                        nfaces.push_back(f_i);
            }
        }

        for (int f_i : nfaces)
        {
            bool b = false;
            for (int f_j : mfaces)
                if (f_i == f_j)
                    b = true;
            if (!b)
                mfaces.push_back(f_i);
        }

        int ii = 0;
        
        //==========================
        //Complex Edge
        while (RES == TOP_UNDEF && ii < medges.size())
        {
            int e_0 = medges[ii];

            std::vector<core::vector3df> slip_vecs;
            core::vector3df v2 = this->getVertex(e_0, 0).V - this->getVertex(e_0, 1).V;

            std::vector<int> bfaces;
            for (int f_i : mfaces)
            {
                for (int e_i : this->faces[f_i].edges)
                {
                    if (e_i == e_0)
                        bfaces.push_back(f_i);
                }
            }

            for (int f_i : bfaces)
            {
                core::vector3df r = v2.crossProduct(this->faces[f_i].m_normal);
                r.normalize();

                if (this->is_point_on_face(f_i, this->getVertex(e_0, 1).V + v2 * 0.5 + r))
                    slip_vecs.push_back(r);
                else
                    slip_vecs.push_back(-r);
            }
            v2.normalize();

            for (int i = 0; i < slip_vecs.size(); i++)
            {
                if (RES != TOP_UNDEF)
                    continue;

                core::vector3df w0 = v0 + v2 * 3 + slip_vecs[i] * 3;
                core::vector3df w1 = v1 + v2 * 3 + slip_vecs[i] * 3;

                core::vector3df ipoint;
                f32 d = 9999;
                f32 dd;
                std::vector<f32> dist;
                std::vector<int> res;

                for (int f_i : mfaces)
                {
                    core::plane3df f_plane = core::plane3df(this->faces[f_i].m_center, this->faces[f_i].m_normal);
                    if (f_plane.getIntersectionWithLine(w1, v0 - v1, ipoint) && this->is_point_on_face(f_i, ipoint))
                    {
                        w1 = v1 + v2 * 10 + slip_vecs[i] * 10;
                        f_plane.getIntersectionWithLine(w1, v0 - v1, ipoint);

                        dd = ipoint.getDistanceFrom(w1);
                        dist.push_back(ipoint.getDistanceFrom(w1));
                        res.push_back(this->classify_point_face(f_i, w1));
                    }
                }
                if (res.size() > 1)
                {
                    double smallest = 9999;
                    int smallest_i;
                    for (int i = 0; i < res.size(); i++)
                    {
                        if (dist[i] < smallest)
                        {
                            smallest_i = i;
                            smallest = dist[i];
                        }
                    }
                    double dif = 9999;
                    for (int i = 0; i < res.size(); i++)
                    {
                        if (i != smallest_i)
                            dif = std::min(fabs(smallest - dist[i]), dif);
                    }

                    if (dif > 0.01)
                    {
                        f32 d = 9999;
                        for (int i = 0; i < res.size(); i++)
                        {
                            if (dist[i] < d)
                            {
                                d = dist[i];
                                RES = res[i];
                            }
                        }
                    }
                }
                else if (res.size() == 1)
                {
                    RES = res[0];
                }
            }
            ii++;
        }
        return RES;
    }

    bool bIsBehindConvex = true;
    bool bIsFrontConvex = false;
    bool bIsFrontConcave = true;
    bool bIsBehindConcave = false;

    if (convex_edges.size() > 0)
    {
        for (int e_i : convex_edges)
        {
            if (this->classify_point_edge(e_i, v0, v1) != TOP_BEHIND)
                bIsBehindConvex = false;
        }

        for (int e_i : convex_edges)
        {
            if (this->classify_point_edge(e_i, v0, v1) == TOP_FRONT)
            {
                bIsFrontConvex = true;
            }
        }

        if (bIsBehindConvex)
            RES = TOP_BEHIND;
        else if (bIsFrontConvex)
            RES = TOP_FRONT;
        else RES = TOP_UNDEF;
    }
    else if (concave_edges.size() > 0)
    {
        for (int e_i : concave_edges)
        {
            if (this->classify_point_edge(e_i, v0, v1) != TOP_FRONT)
                bIsFrontConcave = false;
        }

        for (int e_i : concave_edges)
        {
            if (this->classify_point_edge(e_i, v0, v1) == TOP_BEHIND)
                bIsBehindConcave = true;
        }

        if (bIsBehindConcave)
            RES = TOP_BEHIND;
        else if (bIsFrontConcave)
            RES = TOP_FRONT;
        else RES = TOP_UNDEF;
    }

    return RES;
}

int polyfold::classify_point(core::vector3df v0, LineHolder& graph)
{
    if (this->vertices.size() == 0)
        return TOP_UNDEF;

    //this algorithm can fail in cases where the geometry is not strictly convex/concave,
    //which is the case generally in the main clipping algorithm. Therefore, we start at the most
    //newly added point, which in clipping would be a common intersection point. This (hopefully)
    //guarantees that at that point, the geometry is strictly convex/concave
    for (int w = this->vertices.size() -1; w >0; w--)
    {
        std::vector<core::vector3df> ipoints;
        std::vector<int> face_n;
        core::vector3df axis = v0 - this->vertices[w].V;

        for (int f_i = 0; f_i < this->faces.size(); f_i++)
        {
            const poly_face& f = this->faces[f_i];
            core::plane3df f_plane = core::plane3df(f.m_center, f.m_normal);
            core::vector3df ipoint;

            if (f_plane.getIntersectionWithLine(v0, axis, ipoint) && this->is_point_on_face(f_i, ipoint))
            {
                ipoints.push_back(ipoint);
                face_n.push_back(f_i);
            }
        }

        if (ipoints.size() >= 1)
        {
            int status = -1;

            int res;
            f32 d = 0xFFFF;
            for (int i = 0; i < ipoints.size(); i++)
            {
                f32 r = v0.getDistanceFrom(ipoints[i]);
                if (r < d && r>0.01)
                {
                    res = i;
                    d = r;
                }
            }

            int RES = TOP_UNDEF;

            LineHolder nograph;

            RES = this->classify_point(face_n[res], ipoints[res], v0, nograph);

            if (RES != TOP_UNDEF)
            {
                return RES;
            }
        }
    }
    return TOP_UNDEF;
}
