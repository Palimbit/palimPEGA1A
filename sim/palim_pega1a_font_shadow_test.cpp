// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
#include "Vpalim_pega1a_font_shadow.h"
#include "verilated.h"
#include <iostream>
#include <stdexcept>
static unsigned checks=0;
static void need(bool b,const char*s){checks++;if(!b)throw std::runtime_error(s);}
int main(){try{
 VerilatedContext c;Vpalim_pega1a_font_shadow d{&c};
 auto tick=[&](){d.clk=0;d.eval();d.clk=1;d.eval();c.timeInc(1);};
 auto f2=[](unsigned a){return (a*37+(a>>9)*19+0x5a)&255;};auto f3=[](unsigned a){return (a*71+(a>>7)*13+0x91)&255;};
 d.reset=1;tick();d.reset=0;
 for(unsigned a=0;a<65536;a++){
  d.write_valid=1;d.write_address=a;d.write_planes=15;
  d.write_data=(a&0x2000)?0xffffffffu:((f2(a)<<16)|(f3(a)<<24)|0x1640);tick();
 }
 d.write_valid=0;
 for(unsigned a=0;a<65536;a++)if(!(a&0x2000)){
  d.read_valid=1;d.read_address=a;tick();need(d.read_rsp_valid && d.read_data==(f2(a)|(f3(a)<<8)),"all font banks/gaps/planes");
 }
 d.read_valid=0;d.reset=1;tick();d.reset=0;
 d.read_valid=1;d.read_address=0xc123;tick();need(d.read_data==(f2(0xc123)|(f3(0xc123)<<8)),"warm reset preserves fonts");d.read_valid=0;
 for(unsigned lane:{4u,8u,0u}){
  d.write_valid=1;d.write_address=0xc123;d.write_planes=lane;d.write_data=0x68240000;tick();d.write_valid=0;
  d.read_valid=1;tick();d.read_valid=0;
  unsigned expected=(lane==4?0x24:f2(0xc123))|((lane==8?0x68:f3(0xc123))<<8);
  if(lane==0)expected=0x6824;
  if(lane==8)expected=0x6824;
  need(d.read_data==expected,"font shadow plane-write mask");
 }
 std::cout<<"{\"schema\":\"pega1a-font-shadow-test-v1\",\"passed\":true,\"checks\":"<<checks<<",\"cached_bytes\":65536}\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
