#include "stdafx.h"

#include "IntersectionRoutines.h"

#include "BoundingBox.h"
#include "Frustum.h"
#include "Polygon.h"
#include "Triangle.h"

namespace ECSEngine
{
namespace Intersection
{
namespace
{
float sign(const vec2 p1, const vec2 p2, const vec2 p3)
{
    return (p1.x - p3.x) * (p2.y - p3.y) - (p2.x - p3.x) * (p1.y - p3.y);
}
} // namespace

bool PointInTriangle2D(const Triangle2D& parTriangle, const vec2 parPoint, const bool parStrictlyInside /*= false*/)
{
    float d1, d2, d3;
    bool has_neg, has_pos, has_zeros;

    d1 = sign(parPoint, parTriangle.A, parTriangle.B);
    d2 = sign(parPoint, parTriangle.B, parTriangle.C);
    d3 = sign(parPoint, parTriangle.C, parTriangle.A);

    has_neg = (d1 < 0.f) || (d2 < 0.f) || (d3 < 0.f);
    has_pos = (d1 > 0.f) || (d2 > 0.f) || (d3 > 0.f);
    has_zeros = (d1 == 0.f) || (d2 == 0.f) || (d3 == 0.f);

    if (parStrictlyInside)
    {
        return !has_zeros && !(has_neg && has_pos);
    }
    else
    {
        return !(has_neg && has_pos);
    }
}

bool PointInPolygon2D(const Polygon2D& parPolygon, const vec2 parPoint, const bool parStrictlyInside /*= false*/)
{
    Ray2D ray(parPoint, vec2(1.f, 0.f));
    std::vector<std::pair<bool, LinearComponentIntersection>> intersections;
    if (!RayPolygonIntersections2D(ray, parPolygon, intersections))
        return false;

    u32 nbIntersections = 0;
    forrange(i, 0, intersections.size())
    {
        if (intersections[i].first)
            nbIntersections += 1;
    }

    bool res = nbIntersections & 1;
    return res;
}

bool LinearComponentIntersection2D(const vec2& parPointsDifference, const vec2& parDirectionA, const vec2& parDirectionB, LinearComponentIntersection& outIntersection)
{
    const vec2 rayDirPerp = vec2(-parDirectionA.y, parDirectionA.x);
    const vec2 segDirPerp = vec2(-parDirectionB.y, parDirectionB.x);

    const float denom = Dot(segDirPerp, parDirectionA);

    if (abs(denom) < 0.01f)
        return false;

    const float aFactor = Dot(segDirPerp * -1.f, parPointsDifference) / denom;

    if (aFactor < 0.f)
        return false;

    const float bFactor = Dot(rayDirPerp, parPointsDifference) / (-denom);

    if (bFactor < 0.f)
        return false;

    outIntersection.Intersection1 = aFactor;
    outIntersection.Intersection2 = bFactor;

    return true;
}

bool RaySegmentIntersection2D(const Ray2D& parRay, const Segment2D& parSegment, LinearComponentIntersection& outIntersection)
{
    const vec2 w = parRay.FOrigin - parSegment.Start;
    const vec2 segDirNormalised = parSegment.DirectionNormalized();

    if (abs(Dot(segDirNormalised, parRay.FDirection)) > 0.99f)
    {
        return false;
    }

    const bool res = LinearComponentIntersection2D(w, parRay.FDirection, parSegment.Direction(), outIntersection);

    if (res && outIntersection.Intersection2 > 1.0f)
        return false;

    return res;
}

bool SegmentSegmentIntersection2D(const Segment2D& parSegment1, const Segment2D& parSegment2, LinearComponentIntersection& outIntersection)
{
    const vec2 w = parSegment1.Start - parSegment2.Start;
    const vec2 seg1DirNormalised = parSegment1.DirectionNormalized();
    const vec2 seg2DirNormalised = parSegment2.DirectionNormalized();

    if (abs(Dot(seg1DirNormalised, seg2DirNormalised)) > 0.99f)
    {
        return false;
    }

    const bool res = LinearComponentIntersection2D(w, parSegment1.Direction(), parSegment2.Direction(), outIntersection);

    if (res && (outIntersection.Intersection1 > 1.0f || outIntersection.Intersection2 > 1.0f))
        return false;

    return res;
}

bool SegmentPolygonIntersections2D_StopAtFirstIntersection(const Segment2D& parSegment,
      const Polygon2D& parPolygon,
      bool parDoNotConsiderSegmentEndPoints,
      bool parDoNotConsiderBorder)
{
    // TODO Add a check for goes through if segment in on endpoints
    const u32 polygonSize = (u32)parPolygon.size();
    forrange(i, 1, polygonSize)
    {
        Segment2D s = Segment2D(parPolygon[i - 1], parPolygon[i]);
        LinearComponentIntersection intersection;
        if (Intersection::SegmentSegmentIntersection2D(parSegment, s, intersection))
        {
            if (parDoNotConsiderSegmentEndPoints && (intersection.Intersection1 == 0.0f || intersection.Intersection1 == 1.0f) &&
                  (intersection.Intersection2 > 0.0f && intersection.Intersection2 < 1.0f))
                continue;
            if (parDoNotConsiderBorder && (intersection.Intersection1 == 1.0f || intersection.Intersection2 == 1.0f || intersection.Intersection2 == 0.0f))
                continue;
            return true;
        }
    }

    {
        Segment2D s = Segment2D(parPolygon[polygonSize - 1], parPolygon[0]);
        LinearComponentIntersection intersection;
        if (Intersection::SegmentSegmentIntersection2D(parSegment, s, intersection))
        {
            if (parDoNotConsiderSegmentEndPoints && (intersection.Intersection1 == 0.0f || intersection.Intersection1 == 1.0f))
                return false;
            if (parDoNotConsiderBorder && (intersection.Intersection1 == 1.0f || intersection.Intersection2 == 1.0f || intersection.Intersection2 == 0.0f))
                return false;
            return true;
        }
    }

    return false;
}

bool RayPolygonIntersections2D(const Ray2D& parRay, const Polygon2D& parPolygon, std::vector<std::pair<bool, LinearComponentIntersection>>& outIntersections)
{
    bool result = false;
    const u32 polygonSize = (u32)parPolygon.size();
    outIntersections.resize(polygonSize, std::pair<bool, LinearComponentIntersection>{ false, LinearComponentIntersection() });

    forrange(i, 1, polygonSize)
    {
        Segment2D s = Segment2D(parPolygon[i - 1], parPolygon[i]);
        outIntersections[i - 1].first = Intersection::RaySegmentIntersection2D(parRay, s, outIntersections[i - 1].second);

        result = result || outIntersections[i - 1].first;
    }

    {
        Segment2D s = Segment2D(parPolygon[polygonSize - 1], parPolygon[0]);
        outIntersections[polygonSize - 1].first = Intersection::RaySegmentIntersection2D(parRay, s, outIntersections[polygonSize - 1].second);
        result = result || outIntersections[polygonSize - 1].first;
    }

    return result;
}

bool RayPolygonClosestIntersection2D(const Ray2D& parRay,
      const Polygon2D& parPolygon,
      const bool parDoNotConsiderRayOrigin,
      LinearComponentIntersection& outIntersection,
      u32& outClosestEdgeIndex)
{
    std::vector<std::pair<bool, LinearComponentIntersection>> intersections;
    if (!RayPolygonIntersections2D(parRay, parPolygon, intersections))
        return false;

    bool result = false;
    u32 closestEdgeIndex = -1;
    u32 currentEdge = 0;
    foreachitemconst(inter, intersections)
    {
        if (!inter.first)
        {
            currentEdge++;
            continue;
        }

        if (parDoNotConsiderRayOrigin && inter.second.Intersection1 == 0.f)
        {
            currentEdge++;
            continue;
        }

        if (outIntersection.Intersection1 >= inter.second.Intersection1)
        {
            closestEdgeIndex = currentEdge;
            result = true;
            outIntersection = inter.second;
        }
        currentEdge++;
    }
    outClosestEdgeIndex = closestEdgeIndex;
    AlwaysCheckedAssert(parDoNotConsiderRayOrigin || (result == (outIntersection != LinearComponentIntersection())));
    return result;
}

float ClosestRaySegment(const Ray3D& parRay, const Segment3D& parSegment, float& outSegmentT, vec3& outOnSegment)
{
    const vec3 seg = parSegment.End - parSegment.Start;
    const vec3 fromStart = parRay.FOrigin - parSegment.Start;
    const float a = LengthSq(parRay.FDirection);
    const float e = LengthSq(seg);
    constexpr float epsilon = 1e-6f;

    float rayT = 0.f;
    float segmentT = 0.f;
    if (a <= epsilon && e <= epsilon)
    {
        rayT = 0.f;
        segmentT = 0.f;
    }
    else if (a <= epsilon)
    {
        rayT = 0.f;
        segmentT = Clamp(Dot(seg, fromStart) / e, 0.f, 1.f);
    }
    else if (e <= epsilon)
    {
        segmentT = 0.f;
        rayT = Max(-Dot(parRay.FDirection, fromStart) / a, 0.f);
    }
    else
    {
        const float b = Dot(parRay.FDirection, seg);
        const float c = Dot(parRay.FDirection, fromStart);
        const float f = Dot(seg, fromStart);
        const float denom = a * e - b * b;
        if (denom > epsilon)
            rayT = (b * f - c * e) / denom;
        else
            rayT = 0.f;
        rayT = Max(rayT, 0.f);

        segmentT = (b * rayT + f) / e;
        if (segmentT < 0.f)
        {
            segmentT = 0.f;
            rayT = Max(-c / a, 0.f);
        }
        else if (segmentT > 1.f)
        {
            segmentT = 1.f;
            rayT = Max((b - c) / a, 0.f);
        }
    }

    outSegmentT = segmentT;
    outOnSegment = parSegment.Start + seg * segmentT;
    const vec3 onRay = parRay.FOrigin + parRay.FDirection * rayT;
    return LengthSq(onRay - outOnSegment);
}

bool RayPlaneIntersection3D(const Ray3D& parRay, const Plane& parPlane, float& outIntersection)
{
    const float rndotpn = Dot(parRay.FDirection, parPlane.Normal);
    if (std::abs(rndotpn) < 1e-3)
    {
        outIntersection = -1.f;
        return false;
    }

    outIntersection = Dot((parPlane.Position - parRay.FOrigin), parPlane.Normal) / rndotpn;
    return outIntersection >= 0.f;
}

bool FrustumSphereIntersect(const Frustum& parFrustum, const vec4& parSphere)
{
    MemoryView<const vec4> frustumPlane = parFrustum.GetPlanes();

    foreachitem(plane, frustumPlane)
    {
        const float dist = Dot(plane, parSphere.xyz1());
        if (dist < -parSphere.w)
            return false;
    }

    return true;
}

// false if fully outside, true if inside or intersects
// source https://iquilezles.org/articles/frustumcorrect/
bool FrustumBoundingBoxIntersect(const Frustum& parFrustum, const FrustumCorners& parCorners, const BoundingBox<vec3>& parBox)
{
    MemoryView<const vec4> frustumPlane = parFrustum.GetPlanes();

    const vec3 minB = parBox.Min();
    const vec3 maxB = parBox.Max();
    // check box outside/inside of frustum
    forrange(i, 0, frustumPlane.size())
    {
        int out = 0;
        out += ((Dot(frustumPlane[i], vec4(minB, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(maxB.x, minB.y, minB.z, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(minB.x, maxB.y, minB.z, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(maxB.x, maxB.y, minB.z, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(minB.x, minB.y, maxB.z, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(maxB.x, minB.y, maxB.z, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(minB.x, maxB.y, maxB.z, 1.0f)) < 0.0f) ? 1 : 0);
        out += ((Dot(frustumPlane[i], vec4(maxB.x, maxB.y, maxB.z, 1.0f)) < 0.0f) ? 1 : 0);
        if (out == 8)
            return false;
    }

    // check frustum outside/inside box
    MemoryView<const vec4> frustumCorners = parCorners.GetCorners();

    int out;
    out = 0;
    for (int i = 0; i < 8; i++)
        out += ((frustumCorners[i].x > maxB.x) ? 1 : 0);
    if (out == 8)
        return false;
    out = 0;
    for (int i = 0; i < 8; i++)
        out += ((frustumCorners[i].x < minB.x) ? 1 : 0);
    if (out == 8)
        return false;
    out = 0;
    for (int i = 0; i < 8; i++)
        out += ((frustumCorners[i].y > maxB.y) ? 1 : 0);
    if (out == 8)
        return false;
    out = 0;
    for (int i = 0; i < 8; i++)
        out += ((frustumCorners[i].y < minB.y) ? 1 : 0);
    if (out == 8)
        return false;
    out = 0;
    for (int i = 0; i < 8; i++)
        out += ((frustumCorners[i].z > maxB.z) ? 1 : 0);
    if (out == 8)
        return false;
    out = 0;
    for (int i = 0; i < 8; i++)
        out += ((frustumCorners[i].z < minB.z) ? 1 : 0);
    if (out == 8)
        return false;

    return true;
}

// Arvo's algorithm
bool SphereBoundingBoxIntersect(const vec4& parSphere, const BoundingBox<vec3>& parBox)
{
    float dMin = 0.f;

    if (parSphere.x < parBox.Min().x)
        dMin += (parSphere.x - parBox.Min().x) * (parSphere.x - parBox.Min().x);
    else if (parSphere.x > parBox.Max().x)
        dMin += (parSphere.x - parBox.Max().x) * (parSphere.x - parBox.Max().x);

    if (parSphere.y < parBox.Min().y)
        dMin += (parSphere.y - parBox.Min().y) * (parSphere.y - parBox.Min().y);
    else if (parSphere.y > parBox.Max().y)
        dMin += (parSphere.y - parBox.Max().y) * (parSphere.y - parBox.Max().y);

    if (parSphere.z < parBox.Min().z)
        dMin += (parSphere.z - parBox.Min().z) * (parSphere.z - parBox.Min().z);
    else if (parSphere.z > parBox.Max().z)
        dMin += (parSphere.z - parBox.Max().z) * (parSphere.z - parBox.Max().z);

    if (dMin <= (parSphere.w * parSphere.w))
        return true;

    return false;
}

bool RayAABBIntersection(const Ray3D& parRay, const BoundingBox<vec3>& parAABB, float parMaxDistance, float& outTMin, float& outTMax, i32& outHitAxis, float& outHitSign)
{
    // Tavianator ray-AABB slabs, extended with face tracking + max distance.
    // https://tavianator.com/2011/ray_box.html

    const vec3 InvDir = 1.f / parRay.FDirection;

    float TMin = -std::numeric_limits<float>::max();
    float TMax = std::numeric_limits<float>::max();
    i32 HitAxis = -1;
    float HitSign = 0.f;

    const float Mins[3] = { parAABB.Min().x, parAABB.Min().y, parAABB.Min().z };
    const float Maxs[3] = { parAABB.Max().x, parAABB.Max().y, parAABB.Max().z };
    const float Origins[3] = { parRay.FOrigin.x, parRay.FOrigin.y, parRay.FOrigin.z };
    const float InvDirs[3] = { InvDir.x, InvDir.y, InvDir.z };

    for (i32 Axis = 0; Axis < 3; ++Axis)
    {
        float T1 = (Mins[Axis] - Origins[Axis]) * InvDirs[Axis];
        float T2 = (Maxs[Axis] - Origins[Axis]) * InvDirs[Axis];
        float SignNear = -1.f;
        float SignFar = +1.f;

        if (T1 > T2)
        {
            const float Tmp = T1;
            T1 = T2;
            T2 = Tmp;
            SignNear = +1.f;
            SignFar = -1.f;
        }

        // Entering plane for this axis becomes the global entry → remember face.
        if (T1 > TMin)
        {
            TMin = T1;
            HitAxis = Axis;
            HitSign = SignNear;
        }

        TMax = Min(TMax, T2);

        if (TMin > TMax)
            return false;
    }

    // Clip exit by query budget (entry still allowed behind origin when inside).
    TMax = Min(TMax, parMaxDistance);

    // Same overlap predicate as before, with max-distance clipping on TMax.
    if (!(TMax > Max(TMin, 0.f)))
        return false;

    outTMin = TMin;
    outTMax = TMax;
    outHitAxis = HitAxis;
    outHitSign = HitSign;
    return true;
}

bool RayAABBIntersection(const Ray3D& parRay, const BoundingBox<vec3>& parAABB)
{
    float TMin, TMax, HitSign;
    i32 HitAxis;
    // No distance clip: match previous behavior.
    return RayAABBIntersection(parRay, parAABB, std::numeric_limits<float>::max(), TMin, TMax, HitAxis, HitSign);
}

bool AABBABBBIntersection(const BoundingBox<vec3>& parFirst, const BoundingBox<vec3>& parSecond)
{
    // clang-format off
    return (parFirst.Min().x <= parSecond.Max().x && parFirst.Max().x >= parSecond.Min().x) && 
           (parFirst.Min().y <= parSecond.Max().y && parFirst.Max().y >= parSecond.Min().y) &&
           (parFirst.Min().z <= parSecond.Max().z && parFirst.Max().z >= parSecond.Min().z);
    // clang-format on
}

} // namespace Intersection
} // namespace ECSEngine
