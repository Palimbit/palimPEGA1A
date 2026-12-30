// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Renderer contract from Amstrad PC1640 TR: font selection TABLE, monochrome
// attributes and blink/background-intensity selection. Cursor is disabled.
// Synthetic service/scan inputs; not a measurement of a physical PEGA clock.
#include "Vpalim_pega1a_renderer.h"
#include "verilated.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
static uint64_t checks=0,pixels=0,cases=0;
static void need(bool value,const char* why){checks++;if(!value)throw std::runtime_error(why);}
static unsigned bitmap(unsigned map,unsigned plane){
 static constexpr unsigned patterns[4]={0x81,0x42,0x24,0x18};
 return plane==2?patterns[map]:(patterns[map]^255);
}
struct Geometry {
 unsigned line=1,height=14,underline=13,start=0;
 unsigned cursor_start=0x20,cursor_end=0,cursor_address=0;
 unsigned line_compare=511,mode_control=0;
 unsigned panning=8; // register 13h; 8 is no shift in nine-dot text
};
struct Lab {
 VerilatedContext ctx;Vpalim_pega1a_renderer d{&ctx};
 std::array<unsigned,16> chars{},attrs{};
 unsigned cells=16; // cells per line; the authored 16-cell pattern repeats
 unsigned columns=16; // cells to fetch: one more when the line is panned
 bool scan_pending=false,font_pending=false;unsigned scan_word=0,font_word=0,font_replies=0;
 unsigned scan_base=0,display_y=1,expected_glyph_row=1;int fixed_glyph=-1;
 template<class Wide>void byte(Wide& v,unsigned i,unsigned data){v[i/4]=(v[i/4]&~(255u<<((i%4)*8)))|(data<<((i%4)*8));}
 void byte(QData& v,unsigned i,unsigned data){v=(v&~(QData(255)<<(i*8)))|(QData(data)<<(i*8));}
 void tick(){
  d.clk=0;d.scan_ready=!scan_pending;d.scan_rsp_valid=scan_pending;d.scan_rdata=scan_word;
  d.font_rsp_valid=font_pending;d.font_rdata=font_word;d.eval();
  bool scan=d.scan_valid && d.scan_ready,font=d.font_valid;
  unsigned address=d.scan_address,fa=d.font_read_address;
  if(font_pending)font_replies++;
  if(scan){unsigned i=(address-scan_base)&65535;if(i>=columns)std::cerr<<"scan address="<<address<<" expected base="<<scan_base<<" display line="<<display_y<<" cases="<<cases<<" crtc3="<<d.crtc[3]<<" crtc4="<<d.crtc[4]<<"\n";need(i<columns,"line-compare scan address contract");scan_word=chars[i%16]|(attrs[i%16]<<8);}
  if(font){need(!font_pending,"one font request outstanding");need((fa&31)==expected_glyph_row,"line-compare font row contract");unsigned bank=fa>>14;font_word=fixed_glyph<0 ? bitmap(bank,2)|(bitmap(bank,3)<<8):unsigned(fixed_glyph)*257;}
  d.clk=1;d.eval();ctx.timeInc(1);scan_pending=scan;font_pending=font;
 }
 void prepare(unsigned mode,unsigned maps,bool plane3,bool enable_blink,bool off_phase,bool line_graphics=false,Geometry g={}){
  display_y=g.line;
  bool split=mode<2 && g.line>g.line_compare;
  unsigned source_line=split?g.line-g.line_compare-1:g.line;
  expected_glyph_row=source_line%g.height;
  scan_base=((split?0:g.start)+(source_line/g.height)*16)&65535;
  d.reset=1;d.pixel_ce=0;d.line_tick=0;d.active=0;d.blank=0;d.x=0;d.y=g.line-1;
  d.vtotal=1024;d.hdisplay=9*cells;d.cell_width=9;d.legacy_graphics=0;d.palette_source=1;
  d.seq=0;for(unsigned i=0;i<3;i++)d.gfx[i]=0;for(unsigned i=0;i<5;i++)d.attr[i]=0;for(unsigned i=0;i<7;i++)d.crtc[i]=0;
  byte(d.seq,3,maps);byte(d.crtc,1,16);byte(d.crtc,7,(g.line_compare&256)?16:0);byte(d.crtc,9,g.height-1);byte(d.crtc,10,g.cursor_start);
  byte(d.crtc,11,g.cursor_end);byte(d.crtc,12,g.start>>8);byte(d.crtc,13,g.start&255);
  byte(d.crtc,14,g.cursor_address>>8);byte(d.crtc,15,g.cursor_address&255);
  byte(d.crtc,0x13,8);byte(d.crtc,0x14,g.underline);byte(d.crtc,0x17,g.mode_control);byte(d.crtc,0x18,g.line_compare&255);
  for(unsigned i=0;i<16;i++)byte(d.attr,i,(i&7)|((i&8)?0x38:0));
  byte(d.attr,16,(mode?2:0)|(line_graphics?4:0)|(enable_blink?8:0));byte(d.attr,18,15);byte(d.attr,19,mode<2?g.panning:7);
  d.misc=(mode==0 || mode==4)?1:0;d.ext=(mode>=2?0x40:0)|(plane3?8:0);
  d.mono_mode=8|(enable_blink?32:0);d.color_mode=9;d.color_select=0;d.hercules=mode==3?3:0;d.plantronics=0;
  d.blink=off_phase?16:0;scan_pending=font_pending=false;font_replies=0;tick();tick();d.reset=0;
  d.line_tick=1;tick();d.line_tick=0;
  columns=cells+(mode<2 && g.panning<8);
  unsigned watchdog=0;while(font_replies<columns){tick();need(watchdog++<128*cells,"text row prefetch watchdog");}
  tick();tick();tick();
 }
 void check(unsigned expected,bool mono,const char* why){
  need(d.pixel_color==expected,why);
  unsigned r=(expected&4?42:0)+(expected&8?21:0);
  unsigned g=(expected&2?42:0)+(expected&8?21:0);
  unsigned b=(expected&1?42:0)+(expected&8?21:0);
  need(d.red==r && d.green==g && d.blue==b,mono?"monochrome RGB levels":"EGA font RGB levels");pixels++;
 }
 template<class Oracle>void row(Oracle expected,bool mono,const char* why){
  d.y=display_y;d.line_tick=0;d.active=1;d.pixel_ce=1;
  unsigned previous=0;
  for(unsigned x=0;x<9*cells;x++){
   d.x=x;tick();if(x)check(previous,mono,why);previous=expected(x);
  }
  d.active=0;d.pixel_ce=0;tick();check(previous,mono,why);tick();
  need(!d.underflow && d.missed_pixels==0,"all authored text pixels available");cases++;
 }

};
int main(){try{
 Lab l;
 // Amstrad's table: attribute bit3=1 selects A (bits3:2); bit3=0 B.
 // When maps are equal, bit3 retains its foreground-intensity function.
 for(unsigned plane=2;plane<=3;plane++)for(unsigned maps=0;maps<16;maps++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=(i&1)?15:7;}
  l.prepare(0,maps,plane==3,false,false);
  l.row([&](unsigned x){unsigned a=l.attrs[x/9],map=(a&8)?maps>>2:maps&3;
   bool ink=x%9<8 && (bitmap(map,plane)&(128>>(x%9)));
   return ink?((maps>>2)==(maps&3)?a&15:a&7):0;
  },false,"EGA character-map table pixel");
 }
 // Ninth-dot extension is tested independently of map selection.
 for(unsigned line=0;line<2;line++){
  constexpr unsigned codes[4]={0xbf,0xc0,0xdf,0xe0};
  for(unsigned i=0;i<16;i++){l.chars[i]=codes[i%4];l.attrs[i]=7;}
  l.prepare(0,0,false,false,false,line);
  l.row([&](unsigned x){unsigned code=l.chars[x/9],dot=x%9;
   return (dot<8?(0x81&(128>>dot)):(line && code>=0xc0 && code<=0xdf))?7:0;
  },false,"EGA ninth-dot line-graphics range");
 }
 // Authored table cases from TR1.11.1.2, in EGA mono, MDA and Hercules text.
 constexpr unsigned attributes[16]={0,8,0x80,0x88,1,9,0x81,0x89,7,15,0x87,0x8f,0x70,0x78,0xf0,0xf8};
 for(unsigned mode=1;mode<=3;mode++)for(unsigned plane=2;plane<=3;plane++)
 for(unsigned blink=0;blink<2;blink++)for(unsigned off=0;off<2;off++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=attributes[i];}
  l.prepare(mode,0,plane==3,blink,off);
  l.row([&](unsigned x){unsigned a=attributes[x/9],kind=a&0x77;
   bool ink=x%9<8 && (bitmap(0,plane)&(128>>(x%9)));
   bool visible=ink && !(blink && off && (a&128));
   if(kind==0)return 0u;
   if(kind==0x70){unsigned background=(!blink && (a&128))?15:7;return visible?0u:background;}
   return visible?((a&8)?15u:7u):0u;
  },true,blink && off?"monochrome inverse blink pixel":"monochrome inverse background intensity");
 }
 // EGA cursor displacement: TR Cursor End bits6:5 delay 0..3 character
 // clocks. Stay inside start/end to avoid the manual's boundary ambiguity.
 // Legacy bits6:5 of Cursor End must not gain this EGA displacement.
 l.fixed_glyph=0;
 for(unsigned mode=0;mode<5;mode++)for(unsigned skew=0;skew<4;skew++)
 for(unsigned wrap=0;wrap<2;wrap++)for(unsigned phase=0;phase<2;phase++)
 for(unsigned disabled=0;disabled<2;disabled++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=7;}
  Geometry g;g.height=32;g.line=39;g.start=wrap?0xffe8:0x128;
  unsigned row_base=(g.start+16)&65535;
  unsigned location=wrap?7:5;g.cursor_address=(row_base+location)&65535;
  g.cursor_start=5|(disabled?32:0);g.cursor_end=9|(skew<<5);
  l.prepare(mode,0,false,false,false,false,g);l.d.blink=phase?8:0;
  l.row([&](unsigned x){unsigned expected_column=location+(mode<2?skew:0);
   return !disabled && !phase && x/9==expected_column?7u:0u;
  },mode>0 && mode<4,"EGA cursor displacement contract");
 }
 // Existing PC1640 cursor fix: EGA end=0/start>0 keeps the cursor from
 // start to the last row. Legacy special modes retain their own predicate.
 l.fixed_glyph=0;
 for(unsigned mode=0;mode<5;mode++)for(unsigned start=1;start<32;start++)
 for(unsigned ra=0;ra<32;ra++)for(unsigned phase=0;phase<2;phase++)
 for(unsigned disabled=0;disabled<2;disabled++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=7;}
  Geometry g;g.height=32;g.line=32+ra;g.cursor_start=start|(disabled?32:0);g.cursor_end=0;
  g.cursor_address=16+4;
  l.prepare(mode,0,false,false,false,false,g);l.d.blink=phase?8:0;
  l.row([&](unsigned x){return mode<2 && !disabled && !phase && ra>=start && x/9==4 ?7u:0u;},
    mode>0 && mode<4,"EGA cursor end-zero wrapping");
 }
 // Active underline row: all 32 locations against all 32 row addresses.
 // Empty authored glyph isolates underline from glyph ink; all documented
 // attribute classes and both font planes are checked, cursor disabled.
 for(unsigned ul=0;ul<32;ul++)for(unsigned ra=0;ra<32;ra++)
 for(unsigned plane=2;plane<=3;plane++)for(unsigned blink=0;blink<2;blink++)
 for(unsigned off=0;off<2;off++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=attributes[i];}
  Geometry g;g.height=32;g.line=32+ra;g.underline=ul|0xe0;
  l.prepare(1,0,plane==3,blink,off,false,g);
  l.row([&](unsigned x){unsigned a=attributes[x/9],kind=a&0x77;
   if(kind==0x70)return (!blink && (a&128))?15u:7u;
   bool underline=kind==1 && ra==ul && !(blink && off && (a&128));
   return underline?((a&8)?15u:7u):0u;
  },true,"EGA active underline location contract");
 }
 // Every 9-bit split position, just before/at/after where the renderer has
 // an addressable line. A nonzero start distinguishes clearing MA from
 // continuing the scroll; register17h varies independently of compare18h.
 for(unsigned compare=0;compare<512;compare++)for(int delta=-1;delta<=1;delta++){
  int line=int(compare)+delta;if(line<1 || line>=512)continue;
  Geometry g;g.height=14;g.line=unsigned(line);g.line_compare=compare;
  g.start=0x128;g.mode_control=(compare&1)?0xe3:0;
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=7;}
  l.prepare(0,0,false,false,false,false,g);
  l.row([](unsigned){return 0u;},false,"line-compare empty authored glyph");
 }
 // Horizontal panning of nine-dot text: 8 shows cell 0 at dot 0, 0..7 move
 // the line one to eight dots left and bring in a seventeenth cell. MDA,
 // Hercules and CGA text (modes 2 to 4) ignore the register.
 l.fixed_glyph=-1;
 for(unsigned mode=0;mode<5;mode++)for(unsigned pan=0;pan<=8;pan++)for(unsigned line=1;line<=2;line++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=(i&1)?15:7;}
  Geometry g;g.line=line;g.panning=pan;
  l.prepare(mode,0,false,false,false,false,g);
  unsigned shift=mode<2 && pan<8?pan+1:0;
  l.row([&](unsigned x){unsigned p=x+shift,a=l.attrs[p/9%16];
   return p%9<8 && (bitmap(0,2)&(128>>(p%9)))?a:0u;
  },mode>0 && mode<4,"nine-dot text panning");
 }
 // The widest line CRTC01h can display: 256 characters, the last one in
 // cell 255. Each scan line parity uses its own line buffer.
 l.cells=256;l.fixed_glyph=0xff;
 for(unsigned line=1;line<=2;line++){
  for(unsigned i=0;i<16;i++){l.chars[i]=0x41;l.attrs[i]=i|1;}
  Geometry g;g.line=line;l.prepare(0,0,false,false,false,false,g);
  l.row([&](unsigned x){return x%9<8?(x/9%16)|1u:0u;},false,"256-column line pixel");
 }
 std::cout<<"{\"schema\":\"pega1a-text-attributes-v2\",\"passed\":true,\"cases\":"<<cases<<",\"checks\":"<<checks<<",\"pixels\":"<<pixels<<",\"physical_hardware_validated\":false}\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
