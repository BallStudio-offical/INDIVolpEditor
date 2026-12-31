#include "project.hpp"
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
using json=nlohmann::json;
struct Body { std::string name; SDL_FRect r{}; SDL_Color color{}; bool dynamic=true; float vx=0,vy=0; };
static SDL_Color read_color(const json& j, SDL_Color d){ if(!j.is_array()||j.size()<3)return d; return SDL_Color{(Uint8)std::clamp(j[0].get<int>(),0,255),(Uint8)std::clamp(j[1].get<int>(),0,255),(Uint8)std::clamp(j[2].get<int>(),0,255),255}; }
int main(int argc,char**argv){
 if(argc<2){std::cerr<<"Usage: indivolp-runtime.exe <project-folder>\n";return 2;}
 try{
  auto project=indivolp::load_project(argv[1]); std::ifstream f(project.root/project.entry_scene); json scene; f>>scene;
  int width=1280,height=720; auto sp=project.root/"exprsettigs.json"; if(std::filesystem::is_regular_file(sp)){std::ifstream s(sp);json j;s>>j;width=j.value("width",width);height=j.value("height",height);}
  if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))throw std::runtime_error(SDL_GetError());
  SDL_Window*w=SDL_CreateWindow(project.name.c_str(),width,height,SDL_WINDOW_RESIZABLE); if(!w)throw std::runtime_error(SDL_GetError());
  SDL_Renderer*ren=SDL_CreateRenderer(w,nullptr);if(!ren)throw std::runtime_error(SDL_GetError());
  SDL_SetRenderVSync(ren,1);
  SDL_Color bg=read_color(scene.value("background",json::array({20,24,34})),{20,24,34,255});
  std::vector<Body> bodies;
  if(scene.contains("objects")&&scene["objects"].is_array())for(auto&o:scene["objects"]){
   auto p=o.value("position",json::array({0,0}));auto z=o.value("size",json::array({64,64}));
   Body b; b.name=o.value("name",std::string("Object"));b.r={p.at(0).get<float>(),p.at(1).get<float>(),z.at(0).get<float>(),z.at(1).get<float>()};
   b.color=read_color(o.value("color",json::array({220,220,230})),{220,220,230,255});
   b.dynamic=o.value("body",std::string("dynamic"))!="static"; b.vx=o.value("velocity_x",0.0f);b.vy=o.value("velocity_y",0.0f);bodies.push_back(b);
  }
  bool running=true; Uint64 last=SDL_GetTicks(); const bool*keys=SDL_GetKeyboardState(nullptr);
  while(running){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_EVENT_QUIT||(e.type==SDL_EVENT_KEY_DOWN&&e.key.key==SDLK_ESCAPE))running=false;}
   Uint64 now=SDL_GetTicks();float dt=std::min((now-last)/1000.0f,0.033f);last=now;
   for(auto&b:bodies)if(b.dynamic){
    if(b.name=="Player"){b.vx=(keys[SDL_SCANCODE_RIGHT]?260.0f:0.0f)-(keys[SDL_SCANCODE_LEFT]?260.0f:0.0f);if(keys[SDL_SCANCODE_SPACE]&&std::abs(b.vy)<1.0f)b.vy=-520.0f;}
    b.vy+=scene.value("gravity",900.0f)*dt;b.r.x+=b.vx*dt;b.r.y+=b.vy*dt;
    for(const auto&o:bodies)if(!o.dynamic&&b.r.x<o.r.x+o.r.w&&b.r.x+b.r.w>o.r.x&&b.r.y<o.r.y+o.r.h&&b.r.y+b.r.h>o.r.y&&b.vy>=0){b.r.y=o.r.y-b.r.h;b.vy=0;}
    if(b.r.y+b.r.h>height){b.r.y=height-b.r.h;b.vy=0;}
    if(b.r.x<0)b.r.x=0;if(b.r.x+b.r.w>width)b.r.x=width-b.r.w;
   }
   SDL_SetRenderDrawColor(ren,bg.r,bg.g,bg.b,255);SDL_RenderClear(ren);
   for(auto&b:bodies){SDL_SetRenderDrawColor(ren,b.color.r,b.color.g,b.color.b,255);SDL_RenderFillRect(ren,&b.r);}
   SDL_RenderPresent(ren);
  }
  SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();return 0;
 }catch(const std::exception&e){std::cerr<<"Runtime error: "<<e.what()<<"\n";return 1;}
}