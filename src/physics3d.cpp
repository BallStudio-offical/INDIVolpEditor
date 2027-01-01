#include "physics3d.hpp"

#include <algorithm>
#include <cmath>

namespace indivolp::physics3d {
namespace {

Vec3 add(Vec3 a, Vec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec3 mul(Vec3 a, float s) { return {a.x*s,a.y*s,a.z*s}; }
float dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
float length(Vec3 v) { return std::sqrt(dot(v,v)); }
Vec3 normalize(Vec3 v, Vec3 fallback={1,0,0}) {
    const float l=length(v);
    return l>1.0e-7f ? mul(v,1.0f/l) : fallback;
}
float component(Vec3 v,int axis) { return axis==0?v.x:axis==1?v.y:v.z; }
void set_component(Vec3& v,int axis,float value) {
    if(axis==0)v.x=value; else if(axis==1)v.y=value; else v.z=value;
}

bool sphere_sphere(const Body& a,const Body& b,Contact& contact,
                   std::size_t ia,std::size_t ib) {
    const Vec3 delta=sub(b.position,a.position);
    const float distance=length(delta);
    const float penetration=a.radius+b.radius-distance;
    if(penetration<=0.0f)return false;
    contact={ia,ib,normalize(delta,{1,0,0}),penetration,a.trigger||b.trigger};
    return true;
}

bool box_box(const Body& a,const Body& b,Contact& contact,
             std::size_t ia,std::size_t ib) {
    const Vec3 delta=sub(b.position,a.position);
    const float ox=a.half_extents.x+b.half_extents.x-std::abs(delta.x);
    const float oy=a.half_extents.y+b.half_extents.y-std::abs(delta.y);
    const float oz=a.half_extents.z+b.half_extents.z-std::abs(delta.z);
    if(ox<=0.0f||oy<=0.0f||oz<=0.0f)return false;
    int axis=0; float penetration=ox;
    if(oy<penetration){axis=1;penetration=oy;}
    if(oz<penetration){axis=2;penetration=oz;}
    Vec3 normal{};
    set_component(normal,axis,component(delta,axis)>=0.0f?1.0f:-1.0f);
    contact={ia,ib,normal,penetration,a.trigger||b.trigger};
    return true;
}

bool sphere_box(const Body& sphere,const Body& box,Contact& contact,
                std::size_t is,std::size_t ib) {
    const Vec3 minimum=sub(box.position,box.half_extents);
    const Vec3 maximum=add(box.position,box.half_extents);
    const Vec3 closest{
        std::clamp(sphere.position.x,minimum.x,maximum.x),
        std::clamp(sphere.position.y,minimum.y,maximum.y),
        std::clamp(sphere.position.z,minimum.z,maximum.z)
    };
    Vec3 delta=sub(closest,sphere.position);
    float distance=length(delta);
    float penetration=sphere.radius-distance;
    Vec3 normal{};
    if(distance>1.0e-7f) {
        if(penetration<=0.0f)return false;
        normal=mul(delta,1.0f/distance);
    } else {
        const float gap[6]={
            sphere.position.x-minimum.x,maximum.x-sphere.position.x,
            sphere.position.y-minimum.y,maximum.y-sphere.position.y,
            sphere.position.z-minimum.z,maximum.z-sphere.position.z
        };
        int face=0;
        for(int i=1;i<6;++i)if(gap[i]<gap[face])face=i;
        normal={};
        const int axis=face/2;
        // The normal points from the sphere toward the box; an interior sphere
        // is therefore corrected toward the nearest face by moving opposite it.
        set_component(normal,axis,(face%2==0)?1.0f:-1.0f);
        penetration=sphere.radius+gap[face];
    }
    contact={is,ib,normal,penetration,sphere.trigger||box.trigger};
    return true;
}

bool make_contact(const Body& a,const Body& b,Contact& contact,
                  std::size_t ia,std::size_t ib) {
    if(!a.enabled||!b.enabled)return false;
    if(a.shape==ColliderShape::Sphere&&b.shape==ColliderShape::Sphere)
        return sphere_sphere(a,b,contact,ia,ib);
    if(a.shape==ColliderShape::Box&&b.shape==ColliderShape::Box)
        return box_box(a,b,contact,ia,ib);
    if(a.shape==ColliderShape::Sphere)
        return sphere_box(a,b,contact,ia,ib);
    Contact reversed;
    if(!sphere_box(b,a,reversed,ib,ia))return false;
    contact={ia,ib,mul(reversed.normal,-1.0f),reversed.penetration,reversed.trigger};
    return true;
}

float inverse_mass(const Body& body) {
    return body.dynamic ? 1.0f/std::max(0.001f,body.mass) : 0.0f;
}

void solve_contact(std::vector<Body>& bodies,const Contact& c) {
    Body& a=bodies[c.first];
    Body& b=bodies[c.second];
    if(c.trigger)return;
    const float inv_a=inverse_mass(a),inv_b=inverse_mass(b);
    const float inv_sum=inv_a+inv_b;
    if(inv_sum<=0.0f)return;

    const float correction=std::max(c.penetration-0.001f,0.0f)*0.82f/inv_sum;
    a.position=sub(a.position,mul(c.normal,correction*inv_a));
    b.position=add(b.position,mul(c.normal,correction*inv_b));

    Vec3 relative=sub(b.velocity,a.velocity);
    const float normal_speed=dot(relative,c.normal);
    if(normal_speed>=0.0f)return;
    const float restitution=std::min(a.restitution,b.restitution);
    const float impulse_magnitude=-(1.0f+restitution)*normal_speed/inv_sum;
    const Vec3 impulse=mul(c.normal,impulse_magnitude);
    a.velocity=sub(a.velocity,mul(impulse,inv_a));
    b.velocity=add(b.velocity,mul(impulse,inv_b));

    relative=sub(b.velocity,a.velocity);
    const Vec3 tangent_raw=sub(relative,mul(c.normal,dot(relative,c.normal)));
    const float tangent_length=length(tangent_raw);
    if(tangent_length<=1.0e-7f)return;
    const Vec3 tangent=mul(tangent_raw,1.0f/tangent_length);
    float friction_impulse=-dot(relative,tangent)/inv_sum;
    const float friction=std::sqrt(std::max(0.0f,a.friction*b.friction));
    const float maximum_friction=impulse_magnitude*friction;
    friction_impulse=std::clamp(friction_impulse,-maximum_friction,maximum_friction);
    const Vec3 friction_vector=mul(tangent,friction_impulse);
    a.velocity=sub(a.velocity,mul(friction_vector,inv_a));
    b.velocity=add(b.velocity,mul(friction_vector,inv_b));
}

} // namespace

bool collision_filter_allows(const Body& a,const Body& b) {
    return (a.mask&b.layer)!=0u&&(b.mask&a.layer)!=0u;
}

bool overlaps(const Body& a,const Body& b) {
    if (!collision_filter_allows(a, b)) return false;
    Contact contact;
    return make_contact(a,b,contact,0,1);
}

std::vector<Contact> detect_contacts(const std::vector<Body>& bodies) {
    std::vector<Contact> contacts;
    for(std::size_t i=0;i<bodies.size();++i) {
        if(!bodies[i].enabled)continue;
        for(std::size_t j=i+1;j<bodies.size();++j) {
            if(!collision_filter_allows(bodies[i],bodies[j]))continue;
            Contact contact;
            if(make_contact(bodies[i],bodies[j],contact,i,j))
                contacts.push_back(contact);
        }
    }
    return contacts;
}

void step(std::vector<Body>& bodies,Vec3 gravity,float delta_time,int solver_iterations) {
    if(!std::isfinite(delta_time)||delta_time<=0.0f)return;
    const float dt=std::clamp(delta_time,0.0f,0.05f);
    for(auto& body:bodies) {
        if(!body.enabled||!body.dynamic)continue;
        body.velocity=add(body.velocity,mul(gravity,body.gravity_scale*dt));
        body.position=add(body.position,mul(body.velocity,dt));
    }
    solver_iterations=std::clamp(solver_iterations,1,16);
    for(int iteration=0;iteration<solver_iterations;++iteration) {
        const auto contacts=detect_contacts(bodies);
        for(const auto& contact:contacts)solve_contact(bodies,contact);
    }
}

} // namespace indivolp::physics3d
