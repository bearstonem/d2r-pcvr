#pragma once
#include "edge_culling.h"
#include <openxr/openxr.h>
#include <cstdint>
#include <exception>
#include <utility>
#include <vector>

namespace framevr {
// OpenXR gives visible triangles on the eye's z=-1 plane. Keep their vertices in
// tangent space so a symmetric game projection uses the same physical rays.
struct LensMask {
    std::vector<XrVector2f> rays;
    math::Fov previous{};
    DrawnArea rect{},fit{};
    // False, and nothing kept from it, for a mesh that is missing or broken, or when there is no memory for it.
    bool Read(PFN_xrGetVisibilityMaskKHR query,XrSession session,unsigned eye){
        try{return query&&ReadMesh(query,session,eye);}catch(const std::exception&){return false;}
    }
    bool ReadMesh(PFN_xrGetVisibilityMaskKHR query,XrSession session,unsigned eye){
        XrVisibilityMaskKHR mask{XR_TYPE_VISIBILITY_MASK_KHR};
        const auto read=[&]{return query(session,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,eye,
                                         XR_VISIBILITY_MASK_TYPE_VISIBLE_TRIANGLE_MESH_KHR,&mask)==XR_SUCCESS;};
        if(!read()||mask.vertexCountOutput<3||mask.vertexCountOutput>65536||
           !mask.indexCountOutput||mask.indexCountOutput>393216)return false;
        std::vector<XrVector2f> vertices(mask.vertexCountOutput);
        std::vector<uint32_t> indices(mask.indexCountOutput);
        mask.vertexCapacityInput=mask.vertexCountOutput;mask.vertices=vertices.data();
        mask.indexCapacityInput=mask.indexCountOutput;mask.indices=indices.data();
        if(!read()||mask.vertexCountOutput>vertices.size()||mask.indexCountOutput>indices.size()||
           !mask.indexCountOutput||mask.indexCountOutput%3)return false;
        bool center=false;
        const auto cross=[](XrVector2f a,XrVector2f b){return a.x*b.y-a.y*b.x;};
        for(unsigned i=0;i<mask.indexCountOutput;i+=3){
            XrVector2f v[3];
            for(unsigned j=0;j<3;++j){
                if(indices[i+j]>=mask.vertexCountOutput)return false;
                v[j]=vertices[indices[i+j]];
                if(!(std::abs(v[j].x)<16&&std::abs(v[j].y)<16))return false;
            }
            const float a=cross(v[0],v[1]),b=cross(v[1],v[2]),c=cross(v[2],v[0]);
            if(std::abs(a+b+c)>1e-8f&&((a>=0&&b>=0&&c>=0)||(a<=0&&b<=0&&c<=0)))center=true;
        }
        if(!center)return false;
        vertices.resize(mask.vertexCountOutput);
        for(auto v:vertices)if(!std::isfinite(v.x)||!std::isfinite(v.y))return false;
        rays=std::move(vertices);
        previous={};
        return true;
    }

    DrawnArea Area(const math::Fov& headset,const math::Fov& drawn){
        if(!PlausibleFov(headset)||!PlausibleFov(drawn))return {};
        const auto bounds=HeadsetArea(headset,drawn);
        if(rays.empty())return bounds;
        if(rect==bounds&&previous.left==drawn.left&&previous.right==drawn.right&&
           previous.up==drawn.up&&previous.down==drawn.down)return fit;
        rect=fit=bounds;previous=drawn;
        const float l=std::tan(drawn.left),u=std::tan(drawn.up);
        const float sx=AreaSteps/(std::tan(drawn.right)-l),sy=AreaSteps/(u-std::tan(drawn.down));
        // Expand each vertex by the same angular guard as the manual FOV clip.
        // In units of half-width/height, distances a,b from the nearest sides
        // bound the corner radius by a+b+sqrt(2ab). A rounded rect is convex,
        // so containing every vertex also contains the triangles between them.
        const float t=std::tan(HeadsetMargin);
        float radius=1;
        for(auto v:rays){
            const auto upper=[t](float x){return (x+t)/(1-x*t);};
            if(std::abs(v.x)*t>=1||std::abs(v.y)*t>=1)return fit;
            const float a=2*std::min((-upper(-v.x)-l)*sx-rect.left,rect.right-(upper(v.x)-l)*sx)/(rect.right-rect.left);
            const float b=2*std::min((u-upper(v.y))*sy-rect.top,rect.bottom-(u+upper(-v.y))*sy)/(rect.bottom-rect.top);
            // An expanded ray can reach a side. Only the other distance then limits rounding.
            const float x=std::max(0.f,a),y=std::max(0.f,b);
            radius=std::min(radius,x+y+std::sqrt(2*x*y));
        }
        fit.corner=int(std::floor(radius*AreaSteps));
        return fit;
    }
};
}
