#include "physics3d.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace indivolp::physics3d;

static void test_gravity_and_static_floor() {
    Body floor;
    floor.shape=ColliderShape::Box;
    floor.position={0,-1,0};
    floor.half_extents={5,0.5f,5};
    Body box;
    box.shape=ColliderShape::Box;
    box.position={0,2,0};
    box.half_extents={0.5f,0.5f,0.5f};
    box.dynamic=true;
    box.mass=1;
    std::vector<Body> bodies{floor,box};
    for(int i=0;i<240;++i)step(bodies,{0,-9.81f,0},1.0f/60.0f);
    assert(std::abs(bodies[1].position.y-0.0f)<0.06f);
    assert(std::abs(bodies[1].velocity.y)<0.08f);
    assert(bodies[0].position.y==-1.0f);
}

static void test_sphere_box_and_sphere_sphere() {
    Body box; box.shape=ColliderShape::Box; box.half_extents={1,1,1};
    Body sphere; sphere.shape=ColliderShape::Sphere; sphere.radius=0.5f;
    sphere.position={1.2f,0,0}; sphere.dynamic=true;
    assert(overlaps(box,sphere));
    std::vector<Body> pair{box,sphere};
    step(pair,{0,0,0},1.0f/60.0f);
    assert(pair[1].position.x>1.2f);

    Body other; other.shape=ColliderShape::Sphere; other.radius=0.5f;
    other.position={2.2f,0,0}; other.dynamic=true;
    pair={sphere,other};
    assert(overlaps(pair[0],pair[1]));
    step(pair,{0,0,0},1.0f/60.0f);
    assert(pair[1].position.x>2.2f);
}

static void test_sphere_inside_box_is_separated() {
    Body box;
    box.shape=ColliderShape::Box;
    box.half_extents={1,1,1};
    Body sphere;
    sphere.shape=ColliderShape::Sphere;
    sphere.radius=0.25f;
    sphere.dynamic=true;
    std::vector<Body> bodies{box,sphere};
    step(bodies,{0,0,0},1.0f/60.0f);
    assert(std::abs(bodies[1].position.x)+std::abs(bodies[1].position.y)+
           std::abs(bodies[1].position.z)>0.1f);
}

static void test_triggers_and_collision_layers() {
    Body a; a.dynamic=true; a.trigger=true; a.shape=ColliderShape::Sphere;
    Body b; b.shape=ColliderShape::Sphere; b.position={0.5f,0,0};
    assert(overlaps(a,b));
    std::vector<Body> bodies{a,b};
    const auto contacts=detect_contacts(bodies);
    assert(contacts.size()==1 && contacts[0].trigger);
    const float initial=bodies[0].position.x;
    step(bodies,{0,0,0},1.0f/60.0f);
    assert(bodies[0].position.x==initial);

    bodies[1].layer=2u;
    bodies[0].mask=1u;
    assert(detect_contacts(bodies).empty());
}

int main() {
    test_gravity_and_static_floor();
    test_sphere_box_and_sphere_sphere();
    test_sphere_inside_box_is_separated();
    test_triggers_and_collision_layers();
    std::cout << "INDIVolp 3D physics tests passed\n";
    return 0;
}
