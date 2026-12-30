// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Amstrad TR 1.11.3 and 1.11.5.4: EGA vs MC6845 register accessibility.
// Unlock interruption/consumption tests describe the retained candidate policy;
// they are not independent observations of Paradise silicon.
#include "Vpalim_pega1a_registers.h"
#include "verilated.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
static uint64_t checks=0,cases=0;
static void need(bool ok,const char* why){checks++;if(!ok)throw std::runtime_error(why);}
struct Lab {
 VerilatedContext context;Vpalim_pega1a_registers d{&context};
 void tick(){d.clk=0;d.eval();d.clk=1;d.eval();context.timeInc(1);}
 Lab(){d.enabled=1;d.valid=0;d.rsp_ready=1;d.reset=1;tick();tick();d.reset=0;tick();}
 unsigned io(bool write,unsigned port,unsigned data=0,unsigned stall=0){
  unsigned deadline=0;while(!d.ready){tick();need(deadline++<32,"register request watchdog");}
  d.rsp_ready=stall?0:1;d.write=write;d.port=port;d.wdata=data;d.valid=1;tick();d.valid=0;
  need(d.rsp_valid,"register response available");unsigned result=(unsigned(d.claimed)<<8)|d.rdata;
  for(unsigned i=0;i<stall;i++){tick();need(d.rsp_valid && !d.ready && result==((unsigned(d.claimed)<<8)|d.rdata),"response held under backpressure");}
  d.rsp_ready=1;tick();return result;
 }
 void w(unsigned p,unsigned v,unsigned stall=0){io(true,p,v,stall);}
 unsigned r(unsigned p){return io(false,p);}
 unsigned bank()const{return (d.misc_output&1)?0x3d0:0x3b0;}
 void ext(unsigned value){r(bank()+8);r(bank()+8);w(bank()+11,value);}
 unsigned reg(unsigned index)const{return (d.crtc_regs[index/4]>>((index%4)*8))&255;}
 unsigned attribute(unsigned index)const{return (d.attribute_regs[index/4]>>((index%4)*8))&255;}
 void attr(unsigned index,unsigned value){r(bank()+10);w(0x3c0,index);w(0x3c0,value);}
 void crtc(unsigned index,unsigned value){w(bank()+4,index);w(bank()+5,value);}
 void seed(){ext(0);for(unsigned i=0;i<25;i++)crtc(i,0x80+i);}
};
int main(){try{
 Lab l;
 for(unsigned color=0;color<2;color++){
  l.w(0x3c2,2|color);
  for(unsigned special=0;special<2;special++){
   l.seed();l.ext(special?0x40:0);
   for(unsigned index=0;index<32;index++)for(unsigned value=0;value<256;value++){
    std::array<unsigned,25> before{};for(unsigned i=0;i<25;i++)before[i]=l.reg(i);
    l.crtc(index,value);
    const bool writable=special?index<16:index<25;
    for(unsigned i=0;i<25;i++){
     unsigned expected=(writable && index==i)?value:before[i];
     need(l.reg(i)==expected,special && index>=18?
          "6845 reserved CRTC index changes no register":special && index>=16?
          "6845 lightpen registers are read-only":"EGA CRTC write and invalid index isolation");
    }
    cases++;
   }
   // The data written to an inactive CRTC bank must not reach shared storage.
   const unsigned inactive=color?0x3b4:0x3d4;
   for(unsigned i=0;i<25;i++){
    std::array<unsigned,25> before{};for(unsigned n=0;n<25;n++)before[n]=l.reg(n);
    l.w(inactive,i);l.w(inactive+1,0xff);
    for(unsigned n=0;n<25;n++)need(l.reg(n)==before[n],"unselected CRTC bank must not change storage");
    cases++;
   }
   // Aliases 0/2/4/6 address the same selected CRTC, with a five-bit index.
   for(unsigned a=0;a<8;a+=2){l.w(l.bank()+a,0xe0|14);l.w(l.bank()+a+1,0x31+a);need(l.reg(14)==0x31+a,"CRTC address aliases and index mask");cases++;}
   l.d.lightpen_address=0xabcd;
   for(unsigned index=14;index<18;index++){
    l.w(l.bank()+4,index);unsigned response=l.r(l.bank()+5);
    need(response==(special?(256|(index==16?0xab:index==17?0xcd:l.reg(index))):255),"6845 cursor/lightpen read ownership");cases++;
   }
  }
  // Positive documented key sequence, both selected banks and all payloads.
  for(unsigned value=0;value<256;value++){
   l.ext(value);need(l.d.extended_mode==value,"selected-bank two-read extended write");cases++;
  }
  l.ext(0);l.r(l.bank()+8);l.w(l.bank()+11,0xff);need(l.d.extended_mode==0,"one read must not unlock");
  l.r(l.bank()+8);l.r(l.bank()+8);l.w(l.bank()+11,0x20,7);need(l.d.extended_mode==0x20,"extended write survives response backpressure");
  l.w(l.bank()+11,0);need(l.d.extended_mode==0x20,"candidate key consumed after write");
  l.r(l.bank()+8);l.r(0x278);l.r(l.bank()+8);l.w(l.bank()+11,0);need(l.d.extended_mode==0x20,"candidate unrelated IO interrupts key");
  l.ext(0);
 }
 // Extended bit5 protects palette0..15 and overscan17 only. Index/phase and
 // mode16, plane/diagnostic18, panning19 remain usable while protected.
 for(unsigned color=0;color<2;color++)for(unsigned locked=0;locked<2;locked++){
  l.w(0x3c2,2|color);l.ext(0);
  for(unsigned i=0;i<20;i++)l.attr(i,0x12+i);
  l.ext(locked?0x20:0);
  for(unsigned index=0;index<32;index++)for(unsigned value=0;value<256;value++){
   std::array<unsigned,20> before{};for(unsigned n=0;n<20;n++)before[n]=l.attribute(n);
   l.attr(index,value);
   bool writable=index<20 && !(locked && (index<16 || index==17));
   unsigned mask=(index<16 || index==17 || index==18)?63:15;
   for(unsigned n=0;n<20;n++)need(l.attribute(n)==((writable && n==index)?(value&mask):before[n]),"palette/overscan protection contract");
   need(!l.d.attribute_data_phase,"palette protection preserves index/data phase");cases++;
  }
  l.ext(0);l.attr(2,0x3e);need(l.attribute(2)==0x3e,"palette writes restored after unlocking");
 }
 // Exercise the concrete mode transition: reserved EGA state survives 6845
 // writes and is writable again after returning to EGA.
 l.w(0x3c2,3);l.ext(0);l.crtc(0x12,0x35);l.ext(0x40);l.crtc(0x12,0x77);
 need(l.reg(0x12)==0x35,"6845 reserved CRTC index changes no register");
 l.ext(0);l.crtc(0x12,0x99);need(l.reg(0x12)==0x99,"EGA CRTC state writable after 6845 exit");
 std::cout<<"{\"schema\":\"pega1a-register-contract-v1\",\"passed\":true,\"cases\":"<<cases<<",\"checks\":"<<checks<<",\"physical_hardware_validated\":false}\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
