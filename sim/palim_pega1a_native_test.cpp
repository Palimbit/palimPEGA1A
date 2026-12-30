// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
#include "Vpalim_pega1a_iga.h"
#include "verilated.h"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <fstream>
#include <cstdint>
#include <vector>
static uint64_t checks=0,pixels=0;
static void need(bool b,const std::string&s){checks++;if(!b)throw std::runtime_error(s);}
static uint32_t pattern(unsigned a){uint32_t v=a*0x9e3779b9u+0xa52639d1u;return v^(v>>13);}
struct Lab{
 VerilatedContext c;Vpalim_pega1a_iga d{&c};std::array<uint32_t,65536> mem{};
 struct Req{bool pending=false;unsigned delay=0;uint32_t data=0;};Req cpu,scan;
 unsigned frames=0;uint64_t ticks=0;
 Lab(){d.enabled=1;d.lightpen_button_n=1;d.io_rsp_ready=d.cpu_rsp_ready=1;d.reset=1;for(unsigned i=0;i<5;i++)tick();d.reset=0;
  // The cached profile clears256 metadata entries after reset. Keep the
  // ordinary100-cycle request/reply watchdogs below unchanged after startup.
  for(unsigned i=0;i<257;i++)tick();}
 void tick(){
  d.clk=0;d.vram_ready=!cpu.pending;d.vram_rsp_valid=cpu.pending && !cpu.delay;d.vram_rdata=cpu.data;
  d.scan_ready=!scan.pending;d.scan_rsp_valid=scan.pending && !scan.delay;d.scan_rdata=scan.data;d.eval();
  if(d.vram_valid && d.vram_ready){auto a=d.vram_address;auto v=mem[a];if(d.vram_write){for(unsigned p=0;p<4;p++)if(d.vram_be&(1u<<p))v=(v&~(255u<<(8*p)))|(d.vram_wdata&(255u<<(8*p)));mem[a]=v;}cpu={true,2,v};}
  else if(cpu.pending){if(cpu.delay)cpu.delay--;else if(d.vram_rsp_ready)cpu.pending=false;}
  if(d.scan_valid && d.scan_ready)scan={true,2,mem[d.scan_address]};else if(scan.pending){if(scan.delay)scan.delay--;else if(d.scan_rsp_ready)scan.pending=false;}
  if(d.frame_tick)frames++;
  d.clk=1;d.eval();c.timeInc(1);ticks++;
 }
 unsigned io(bool wr,unsigned p,unsigned v=0){
  unsigned n=0;while(!d.io_ready){tick();need(n++<100,"IO request watchdog");}
  d.io_write=wr;d.io_port=p;d.io_wdata=v;d.io_valid=1;tick();d.io_valid=0;
  n=0;while(!d.io_rsp_valid){tick();need(n++<100,"IO response watchdog");}auto r=d.io_rdata;tick();return r;
 }
 void w(unsigned p,unsigned v){io(true,p,v);}unsigned r(unsigned p){return io(false,p);}
 void seq(unsigned i,unsigned v){w(0x3c4,i);w(0x3c5,v);}void gfx(unsigned i,unsigned v){w(0x3ce,i);w(0x3cf,v);}
 void crtc(unsigned i,unsigned v){unsigned p=(d.misc_output&1)?0x3d4:0x3b4;w(p,i);w(p+1,v);}
 void attr(unsigned i,unsigned v){r((d.misc_output&1)?0x3da:0x3ba);w(0x3c0,i);w(0x3c0,v);}
 void ext(unsigned v){unsigned p=(d.misc_output&1)?0x3d8:0x3b8;r(p);r(p);w(p+3,v);}
 unsigned access(bool wr,unsigned a,unsigned v=0){unsigned n=0;while(!d.cpu_ready){tick();need(n++<100,"CPU request watchdog");}d.cpu_address=a;d.cpu_write=wr;d.cpu_wdata=v;d.cpu_valid=1;tick();d.cpu_valid=0;n=0;while(!d.cpu_rsp_valid){tick();need(n++<100,"CPU reply watchdog");}need(!d.cpu_error,"unexpected CPU memory error");auto out=d.cpu_rdata;tick();return out;}
 void program(bool special,bool color,bool graphics,unsigned width,unsigned height,unsigned rh,unsigned scale=1){
  w(0x3c2,(color?1:0)|2|(height>=350?4:0));ext(0);seq(1,1);seq(2,15);seq(3,0);seq(4,6);gfx(0,0);gfx(1,0);gfx(3,0);gfx(5,0);gfx(6,4);gfx(8,255);
  for(unsigned i=0;i<16;i++)attr(i,i);attr(16,graphics?1:4);attr(17,0);attr(18,15);attr(19,0);
  if(!special && scale==2)seq(1,9);
  unsigned cw=special?(color?((graphics || scale==2)?16:8):(graphics?16:9)):8*scale;
  unsigned cols=width/cw;
  if(special){crtc(0,cols+15);crtc(1,cols);crtc(2,cols+3);crtc(3,10);crtc(4,height/rh+2);crtc(5,2);crtc(6,height/rh);crtc(7,height/rh+1);crtc(9,rh-1);}
  else {crtc(0,cols+14);crtc(1,cols-1);crtc(2,cols);crtc(3,cols+10);crtc(4,cols+2);crtc(5,(cols+8)&31);crtc(6,(height+29)&255);crtc(7,((height+29)>>8)|(((height-1)>>8)<<1)|(((height+5)>>8)<<2)|((height>>8)<<3));crtc(9,rh-1);crtc(0x10,(height+5)&255);crtc(0x11,0x30|((height+9)&15));crtc(0x12,(height-1)&255);crtc(0x13,cols/2);crtc(0x17,0xe3);crtc(0x18,255);crtc(0x15,height&255);crtc(0x16,(height+20)&31);}
  crtc(10,0x20);crtc(11,0);crtc(12,0);crtc(13,0);crtc(14,255);crtc(15,255);
  // Legacy cursor registers 10/11 overlap the EGA preset row height, not EGA IRQ.
  if(!special){crtc(0x11,0x30|((height+9)&15));crtc(7,((height+29)>>8)|(((height-1)>>8)<<1)|(((height+5)>>8)<<2)|((height>>8)<<3)|16);}
  w(0x3bf,3);w(color?0x3d8:0x3b8,(graphics?2:0)|8|(scale==2?0:1)|(graphics&&color?16:0));w(0x3d9,15);w(0x3dd,0);ext(special?0x40:0);
  r(color?0x3da:0x3ba);w(0x3c0,0x20);frames=0;
 }
 void pixel_test(const std::string&name,bool special,bool color,bool graphics,unsigned width,unsigned height,unsigned rh,unsigned plan=0,unsigned font_case=0,unsigned pan=0,unsigned scale=1,unsigned page=0,bool cga_low=false,int split_compare=-1,unsigned start=0){
  program(special,color,graphics,width,height,rh,scale);if(plan)w(0x3dd,plan);
  if(font_case){seq(3,6);ext(8);}if(pan)attr(19,pan);r(color?0x3da:0x3ba);w(0x3c0,0x20);
  if(page)w(0x3c2,(color?1:0)|2|(height>=350?4:0)|32);
  if(cga_low)w(0x3d8,0x0b);
  if(split_compare>=0){
   need(!special && !page && !pan,"split test uses EGA with no page/panning");
   crtc(7,((height+29)>>8)|(((height-1)>>8)<<1)|(((height+5)>>8)<<2)|((height>>8)<<3)|((unsigned(split_compare)>>8)<<4));
   crtc(0x18,unsigned(split_compare)&255);crtc(12,start>>8);crtc(13,start&255);
  }
  for(unsigned a=0;a<mem.size();a++)mem[a]=pattern(a);
  if(!graphics)for(unsigned a=0;a<80*30;a++){unsigned b=page*0x8000+a;mem[b]=(mem[b]&0xffff0000)|((a*23)&255)|((special&&!color?7:(font_case ? (a%15+1):((a%7+1)&7)))<<8);}
  if(!graphics){
   // Populate fonts through the real CPU planar write path; direct test-memory
   // seeding is insufficient for a coherent on-chip shadow.
   unsigned desired_ext=special?0x40:font_case?8:0;ext(0);seq(4,6);gfx(6,4);gfx(5,0);gfx(0,0);gfx(1,0);gfx(3,0);gfx(8,255);
   unsigned plane=font_case?3:2;seq(2,1u<<plane);
   for(unsigned bank=0;bank<4;bank++)if(font_case?(bank==1||bank==2):bank==0)
    for(unsigned a=0;a<8192;a++){unsigned off=bank*0x4000+a;unsigned b=(mem[off]>>(plane*8))&255;access(true,0xa0000+off,b);}
   seq(2,15);ext(desired_ext);
  }
  std::vector<unsigned char> image(width*height*3);
  uint64_t count=0;unsigned old_frames=frames;auto deadline=ticks+10000000;
  while(frames<old_frames+3 && ticks<deadline){
   tick();if(frames<old_frames+2 || !d.pixel_ce || !d.active)continue;
   unsigned x=d.x,y=d.y;need(x<width&&y<height,name+" display extent");unsigned expected=0;
   bool below_split=split_compare>=0 && y>unsigned(split_compare);
   unsigned source_y=below_split?y-unsigned(split_compare)-1:y;
   unsigned origin=below_split?0:start;
   if(!graphics){
    unsigned cwidth=special&&!color?9:8*scale,col=(x+pan)/cwidth,dot=((x+pan)%cwidth)/scale,a=origin+(source_y/rh)*(width/cwidth)+col;
    auto w=mem[page*0x8000+a];unsigned ch=w&255,at=(w>>8)&255;unsigned bank=font_case?((at&8)?1:2):0;unsigned glyph=(mem[bank*0x4000+ch*32+source_y%rh]>>(font_case?24:16))&255;bool ink=dot<8?bool(glyph&(128>>dot)):(ch>=0xc0&&ch<=0xdf&&bool(glyph&1));expected=ink?(at&(font_case?7:15)):((at>>4)&15);
   }else if(!special){auto w=mem[origin+source_y*(width/(8*scale))+(x+pan)/(8*scale)];for(unsigned p=0;p<4;p++)expected|=((w>>(p*8+7-(((x+pan)/scale)%8)))&1)<<p;}
   else {
    unsigned a=(y/rh)*(width/16)+x/16+(color?(y&1)*0x1000:(y&3)*0x1000);
    auto w=mem[a];unsigned bits=((w&255)<<8)|((w>>8)&255),extra=((mem[a^0x2000]&255)<<8)|((mem[a^0x2000]>>8)&255);
    if(plan&16){unsigned sh=14-2*((x%16)/2);expected=((bits>>sh)&3)|(((extra>>sh)&3)<<2);}
    else if(plan&32){unsigned p=((bits>>(15-x%16))&1)|(((extra>>(15-x%16))&1)<<1);static const unsigned pal[]={0,2,4,6};expected=pal[p];}
    else if(cga_low){unsigned p=(bits>>(14-2*((x%16)/2)))&3;static const unsigned palette[]={15,2,4,6};expected=palette[p];}
    else expected=(bits&(0x8000>>(x%16)))?15:0;
   }
   if(d.pixel_color!=expected)throw std::runtime_error(name+" pixel x="+std::to_string(x)+" y="+std::to_string(y)+" actual="+std::to_string(d.pixel_color)+" expected="+std::to_string(expected));
   unsigned er,eg,eb;
   if(special){er=(expected&4?42:0)+(expected&8?21:0);eg=(expected&2?42:0)+(expected&8?21:0);eb=(expected&1?42:0)+(expected&8?21:0);if(expected==6)eg=21;}
   else {er=(expected&4?42:0);eg=(expected&2?42:0);eb=(expected&1?42:0)+(expected&8?21:0);}
   need(d.red==er && d.green==eg && d.blue==eb,name+" RGB/scan availability x="+std::to_string(x)+" y="+std::to_string(y));
   auto pos=(y*width+x)*3;image[pos]=d.red*255/63;image[pos+1]=d.green*255/63;image[pos+2]=d.blue*255/63;
   pixels++;count++;
  }
  need(frames>=old_frames+3,name+" frame watchdog");need(count>=uint64_t(width)*height,name+" whole active frame observed");
  std::ofstream f(name+".ppm",std::ios::binary);f<<"P6\n"<<width<<' '<<height<<"\n255\n";f.write(reinterpret_cast<const char*>(image.data()),image.size());
  std::cerr<<name<<" pixels="<<count<<'\n';
 }
};
int main(){try{Lab l;
 l.w(0x3c2,3);l.seq(2,15);l.seq(4,6);l.gfx(0,0);l.gfx(1,0);l.gfx(3,0);l.gfx(5,0);l.gfx(8,255);
 for(unsigned map=0;map<4;map++)for(unsigned chain=0;chain<2;chain++)for(unsigned sequential=0;sequential<2;sequential++){
  l.gfx(6,(map<<2)|(chain<<1));l.seq(4,sequential?6:2);
  for(unsigned a=0;a<65536;a++)l.mem[a]=pattern(a);
  unsigned base=map<2?0xa0000:map==2?0xb0000:0xb8000,size=map==0?0x20000:map==1?0x10000:0x8000;
  for(unsigned off=0;off<size;off+=127){unsigned index=chain?((off>>1)&65535):(off&65535),value=(off*13+91)&255;
   if(chain && !sequential)index&=32767;auto old=l.mem[index];l.access(true,base+off,value);unsigned mask=sequential?15:(off&1?10:5);uint32_t exp=old;
   for(unsigned p=0;p<4;p++)if(mask&(1u<<p))exp=(exp&~(255u<<(p*8)))|(value<<(p*8));need(l.mem[index]==exp,"aperture/chain write lane");
   l.gfx(4,2);unsigned rp=chain?(2|(off&1)):2;need(l.access(false,base+off)==((exp>>(rp*8))&255),"aperture/chain read plane");
  }
  need(l.access(false,base-1)==255,"below aperture open bus");need(l.access(false,base+size)==255,"above aperture open bus");
 }
 // Original IGA BIOS mode4 register combination; misc bit5 is not a graphics page.
 l.w(0x3c2,0x23);l.ext(0);l.seq(2,3);l.seq(4,2);l.gfx(5,32);l.gfx(6,14);l.gfx(8,255);l.attr(16,1);
 l.mem[0]=l.mem[0x8000]=0;
 l.access(true,0xb8000,0x5a);l.access(true,0xb8001,0xa5);
 need(l.mem[0]==0xa55a && l.mem[0x8000]==0,"BIOS CGA graphics must not select text page");
 l.pixel_test("EGA640x200",false,true,true,640,200,1);
 l.pixel_test("EGA640x350",false,true,true,640,350,1);
 l.pixel_test("EGA350-split260-start80",false,true,true,640,350,1,0,0,0,1,0,false,260,80);
 l.pixel_test("EGAtext-split133-start40",false,true,false,640,350,14,0,0,0,1,0,false,133,40);
 l.pixel_test("EGA80text14",false,true,false,640,350,14);
 l.pixel_test("EGA-text-upper-page",false,true,false,640,350,14,0,0,0,1,1);
 l.pixel_test("EGA-font-plane3",false,true,false,640,350,14,0,1);
 l.pixel_test("EGA-pan5",false,true,true,640,350,1,0,0,5);
 l.pixel_test("EGA320x200",false,true,true,640,200,1,0,0,0,2);
 l.pixel_test("CGA640",true,true,true,640,200,2);
 l.pixel_test("CGA80text",true,true,false,640,200,8);
 l.pixel_test("CGA40text",true,true,false,640,200,8,0,0,0,2);
 l.pixel_test("CGA320x4",true,true,true,640,200,2,0,0,0,1,0,true);
 l.pixel_test("MDAtext",true,false,false,720,350,14);
 l.pixel_test("Hercules",true,false,true,720,348,4);
 l.pixel_test("Plantronics320x16",true,true,true,640,200,2,16);
 l.pixel_test("Plantronics640x4swap",true,true,true,640,200,2,96);
 // Reset the IGA while a backend scan read is in flight. The backend survives,
 // as it does on a warm motherboard reset, and holds its old reply until ready.
 l.program(false,true,true,640,200,1);
 while(!l.scan.pending)l.tick();l.d.reset=1;l.tick();l.d.reset=0;
 for(unsigned i=0;i<257;i++)l.tick(); // drain old scan and finish metadata reset
 l.pixel_test("EGA-after-warm-pending-scan",false,true,true,640,200,1);
 l.program(true,true,true,640,200,2);l.w(0x3dd,16);l.access(true,0xb8000,0xa1);l.access(true,0xbc000,0xb2);
 l.w(0x3dd,80);need(l.access(false,0xb8000)==0xb2 && l.access(false,0xbc000)==0xa1,"Colorplus CPU windows swap");
 l.access(true,0xb8000,0xc3);l.w(0x3dd,16);need(l.access(false,0xbc000)==0xc3,"Colorplus swapped write physical bank");
 l.program(true,true,false,640,200,8);l.access(true,0xb8000,0x41);l.w(0x3c2,35);l.access(true,0xb8000,0x5a);
 need((l.mem[0x8000]&255)==0x5a && (l.mem[0]&255)==0x41,"upper 64K text page physical separation");l.w(0x3c2,3);need(l.access(false,0xb8000)==0x41,"lower text page retained");
 // IRQ latch/clear/disable, checked through the public status port.
 l.program(false,true,true,640,350,1);l.crtc(0x11,0x17);
 unsigned deadline=0;while(!l.d.irq_pending){l.tick();need(deadline++<3000000,"vertical IRQ watchdog");}
 need(l.r(0x3c2)&128,"vertical IRQ status");l.crtc(0x11,7);l.tick();need(!l.d.irq_pending,"vertical IRQ clear");
 l.crtc(0x11,0x37);auto frame=l.frames;while(l.frames<frame+2)l.tick();need(!l.d.irq_pending,"vertical IRQ disable");
 l.program(true,true,false,640,200,8);deadline=0;while(!(l.d.x==43 && l.d.y==16)){l.tick();need(deadline++<3000000,"lightpen positioning watchdog");}
 need(l.r(0x3da)&4,"lightpen open switch polarity");
 // Choose a stable cell away from MA changes, derive capture from public beam.
 unsigned pen_expected=(l.d.y/8)*80+l.d.x/8;l.d.lightpen=1;l.tick();l.d.lightpen=0;
 need(l.d.pen_address==pen_expected,"lightpen current MA");need(l.r(0x3da)&2,"lightpen latch");
 l.crtc(16,0);l.w(0x3d4,16);unsigned high=l.r(0x3d5);l.w(0x3d4,17);unsigned low=l.r(0x3d5);
 need(((high<<8)|low)==pen_expected,"legacy lightpen readable CRTC");l.w(0x3db,0);need(!(l.r(0x3da)&2),"lightpen clear");
 l.d.lightpen_button_n=0;need(!(l.r(0x3da)&4),"lightpen closed switch polarity");

 // CGA mode through the EGA BIOS path: writes are real CPU transactions.
 l.program(false,true,true,640,200,2,2);l.w(0x3c2,0x23);l.seq(1,11);l.seq(2,3);l.seq(4,2);l.gfx(5,32);l.gfx(6,14);l.crtc(0x17,0xa2);l.attr(18,3);l.r(0x3da);l.w(0x3c0,0x20);
 auto authored=[](unsigned a){return ((a*37+(a/80)*13)^0x5a)&255;};
 for(unsigned a=0;a<16384;a++)l.access(true,0xb8000+a,authored(a));
 unsigned begin=l.frames;uint64_t checked_cga=0;
 while(l.frames<begin+3){l.tick();if(l.frames<begin+2||!l.d.pixel_ce||!l.d.active)continue;
  unsigned x=l.d.x,y=l.d.y,a=(y&1)*8192+(y/2)*80+x/8;
  unsigned expected=(authored(a)>>(6-2*((x/2)&3)))&3;
  need(l.d.pixel_color==expected,"BIOS CGA EGA interleaved row pixel x="+std::to_string(x)+" y="+std::to_string(y)+" actual="+std::to_string(l.d.pixel_color)+" expected="+std::to_string(expected));checked_cga++;
 }
 need(checked_cga>=128000,"BIOS CGA whole frame");

 // Authored byte pattern, actual unmodified40100 BIOS mode6 register image.
 // CPU bytes are linear plane0; RA0 selects the alternate8KiB byte bank.
 for(unsigned origin:{0u,128u}){
  l.program(false,true,true,640,200,2,1);l.w(0x3c2,0x23);l.seq(1,1);l.seq(2,1);l.seq(4,6);
  l.gfx(0,0);l.gfx(1,0);l.gfx(3,0);l.gfx(4,0);l.gfx(5,0);l.gfx(6,12);l.gfx(7,0);l.gfx(8,255);
  const unsigned regs[25]={0x70,0x4f,0x59,0x2d,0x5e,6,4,0x11,0,1,0,1,0,0,0,0,0xe0,0x23,0xc7,0x28,0,0xdf,0xef,0xc2,0xff};
  for(unsigned i=0;i<25;i++)l.crtc(i,regs[i]);l.crtc(12,origin>>8);l.crtc(13,origin&255);
  for(unsigned i=0;i<16;i++)l.attr(i,i?0x17:0);l.attr(16,1);l.attr(17,0);l.attr(18,1);l.attr(19,0);l.r(0x3da);l.w(0x3c0,0x20);
  auto authored6=[](unsigned a){return ((a&255)^(a>>8)^0x5a)&255;};
  for(unsigned a=0;a<16384;a++)l.access(true,0xb8000+a,authored6(a));
  for(unsigned a=0;a<16384;a++)need(l.access(false,0xb8000+a)==authored6(a),"BIOS CGA640 CPU byte readback");
  unsigned begin=l.frames;uint64_t checked6=0;
  while(l.frames<begin+3){l.tick();if(l.frames<begin+2||!l.d.pixel_ce||!l.d.active)continue;
   unsigned x=l.d.x,y=l.d.y,a=(y&1)*8192+origin+(y/2)*80+x/8;
   unsigned expected=(authored6(a)>>(7-(x&7)))&1;
   if(l.d.pixel_color!=expected)throw std::runtime_error("BIOS CGA640 byte bank pixel x="+std::to_string(x)+" y="+std::to_string(y)+" actual="+std::to_string(l.d.pixel_color)+" expected="+std::to_string(expected));
   checked6++;pixels++;checks++;
  }
  need(checked6>=128000,"BIOS CGA640 complete frame");
 }
 l.d.enabled=0;need(l.r(0x3da)==255,"disabled IGA IO");need(l.access(false,0xb8000)==255,"disabled IGA memory");
 std::cout<<"{\"schema\":\"pega1a-native-test-v1\",\"checks\":"<<checks<<",\"pixels\":"<<pixels<<",\"passed\":true,\"physical_hardware_validated\":false}\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
