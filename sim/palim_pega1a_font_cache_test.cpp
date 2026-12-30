// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
#include "Vpalim_pega1a_font_cache.h"
#include "verilated.h"
#include <array>
#include <iostream>
#include <stdexcept>
#include <cstdint>
static uint64_t checks=0,cases=0;
static void need(bool b,const char*s){++checks;if(!b)throw std::runtime_error(s);}
struct Lab {
 VerilatedContext ctx; Vpalim_pega1a_font_cache d{&ctx};std::array<uint32_t,65536> mem{};
 bool pending=false,write_accepted=false;unsigned left=0,latency=7;uint32_t reply=0;uint64_t reads=0;
 Lab(){for(unsigned a=0;a<mem.size();++a)mem[a]=(a*0x9e3779b9u)^0x1640512a;reset();}
 void tick(){
  d.clk=0;d.mem_ready=!pending;d.mem_rsp_valid=pending&&!left;d.mem_rdata=reply;d.eval();
  write_accepted=d.write_valid&&d.write_ready&&!d.reset;
  if(write_accepted){auto &v=mem[d.write_address];for(unsigned p=0;p<4;++p)if(d.write_planes&(1u<<p))v=(v&~(255u<<(8*p)))|(d.write_data&(255u<<(8*p)));}
  if(d.mem_valid&&d.mem_ready){need(!pending,"one outstanding cache request");pending=true;left=latency;reply=mem[d.mem_address];++reads;}
  else if(pending){if(left)--left;else pending=false;}
  d.clk=1;d.eval();ctx.timeInc(1);
 }
 void reset(){d.read_valid=d.write_valid=0;d.reset=1;tick();d.reset=0;
  for(unsigned n=0;n<256;n++){d.eval();need(!d.write_ready&&!d.mem_valid&&!d.read_rsp_valid,"metadata clear blocks requests exactly256cycles");tick();}
  d.eval();need(d.write_ready&&!d.mem_valid&&!d.read_rsp_valid,"metadata clear completes in256cycles");
 }
 void write(unsigned a,unsigned lanes,uint32_t v){d.write_valid=1;d.write_address=a;d.write_planes=lanes;d.write_data=v;unsigned n=0;do{tick();need(++n<512,"cache write handshake watchdog");}while(!write_accepted);d.write_valid=0;}
 void read(unsigned a,int race=-1,unsigned lanes=12,unsigned other=0,unsigned requested_planes=3){
  ++cases;d.read_planes=requested_planes;d.read_address=a;d.read_valid=1;tick();d.read_valid=0;bool queued=false,accepted=false;
  for(unsigned t=0;t<512;++t){
   if(int(t)==race)queued=true;
   d.write_valid=queued&&!accepted;d.write_address=other?other:a;d.write_planes=lanes;d.write_data=0xa53c719e;
   tick();accepted|=write_accepted;d.write_valid=0;
   if(d.read_rsp_valid){
    unsigned mask=(requested_planes&1?255u:0u)|(requested_planes&2?65280u:0u);
    need(((d.read_data^(mem[a]>>16))&mask)==0,"font cache coherent data/maps/planes");
    if(queued&&!accepted)write(other?other:a,lanes,0xa53c719e);return;
   }
  }
  throw std::runtime_error("font cache reply watchdog");
 }
};
int main(){try{
 Lab l;
 for(unsigned delay:{1u,7u,23u}){
  l.latency=delay;l.reset();
  // A renderer pulse during the reset sweep must be retained, with no stale
  // response or premature memory request; a second reset restarts the sweep.
  l.write(0x4017,12,0x12830000);l.write(0x8017,12,0x92140000);
  l.read(0x4017);l.read(0x8017);
  l.d.reset=1;l.tick();l.d.reset=0;auto reset_reads=l.reads;
  l.read(0x4017);l.read(0x8017);
  need(l.reads==reset_reads+2,"reset invalidates both metadata banks");
  l.d.reset=1;l.tick();l.d.reset=0;for(unsigned n=0;n<17;n++)l.tick();
  l.d.reset=1;l.tick();l.d.reset=0;l.read(0x8017);
  // Populate a single lane. Its first read must hit, while the other lane
  // remains invalid and must be obtained from backing VRAM, never invented.
  l.write(0x8015,4,0x71a20000);auto before=l.reads;
  l.read(0x8015,-1,12,0,1);need(l.reads==before,"write allocated font lane must hit");
  l.read(0x8015);need(l.reads==before+1,"missing plane must fetch backing VRAM");
  for(unsigned ma=0;ma<4;++ma)for(unsigned mb=ma+1;mb<4;++mb){
   l.reset();
   for(unsigned ch=0;ch<256;++ch)for(unsigned row=0;row<32;++row)for(unsigned map:{ma,mb}){
    unsigned a=(map<<14)|(ch<<5)|row;
    l.write(a,4,0x71830000u^(a<<16));l.write(a,8,0xc1290000u^(a<<16));
   }
   before=l.reads;
   for(unsigned ch=0;ch<256;++ch)for(unsigned row=0;row<32;++row){
    l.read((ma<<14)|(ch<<5)|row);l.read((mb<<14)|(ch<<5)|row);
   }
   need(l.reads==before,"two complete arbitrary font maps retained without SDRAM");
  }
  for(unsigned map=0;map<4;++map)for(unsigned row=0;row<32;++row)for(unsigned ch=0;ch<256;++ch){
   unsigned a=(map<<14)|(ch<<5)|row;l.read(a);
   auto count=l.reads;l.read(a);need(l.reads==count,"repeated font read hits without SDRAM");
  }
  for(unsigned lanes=0;lanes<16;++lanes)for(unsigned map=0;map<4;++map){
   unsigned a=(map<<14)|0x164;l.read(a);l.write(a,lanes,0xde92a516);l.read(a);
   l.write(a^0x8000,lanes,0x33241100);l.read(a); // index conflict, distinct map tag
   l.write(a^0x2000,lanes,0x91723546);l.read(a); // gap does not alias a glyph
  }
  // A write offered on every lookup/miss/reply phase must wait for the
  // advertised handshake, then be visible to the following read.
  for(unsigned phase=0;phase<40;++phase)for(unsigned lanes=0;lanes<16;++lanes){
   l.reset();unsigned a=0x4017;l.write(a,15,0x72835a14u^phase);l.reset();l.read(a,int(phase),lanes);
   l.read(a); // verify both returned data and the installed entry
  }
  for(unsigned phase=0;phase<40;++phase){
   l.reset();l.write(0xc417,15,0x16723341u^phase);l.read(0xc417,int(phase),12,0x4417);l.read(0xc417);
  }
  l.reset();l.d.read_valid=1;l.d.read_address=0x880;l.tick();l.d.read_valid=0;
  for(unsigned i=0;i<5;++i)l.tick();l.reset();l.read(0x4880);
 }
 std::cout<<"{\"passed\":true,\"cases\":"<<cases<<",\"checks\":"<<checks<<",\"memory_reads\":"<<l.reads<<",\"latencies\":[1,7,23],\"all_maps\":4,\"all_rows\":32,\"all_characters\":256,\"write_masks\":16}\n";
 return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
