// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Authored independent Boolean/pixel oracle plus protocol/address tests.
#include "Vpalim_pega1a_frontend.h"
#include "verilated.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>

static uint64_t checks=0, cases=0;
static void need(bool condition,const std::string& reason) {
    ++checks; if(!condition) throw std::runtime_error(reason);
}
static uint32_t pattern(unsigned address,unsigned salt=0) {
    uint32_t out=0;
    for(unsigned p=0;p<4;p++) {
        unsigned v=(address*37u+(address>>8)*71u+p*53u+salt*19u) & 255;
        out |= v<<(p*8);
    }
    return out;
}
static uint32_t reference_write(uint32_t latch,unsigned data,unsigned mode,
    unsigned sr,unsigned en,unsigned rotate,unsigned op,unsigned mask) {
    uint32_t result=0;
    for(unsigned p=0;p<4;p++) for(unsigned bit=0;bit<8;bit++) {
        bool old=(latch>>(p*8+bit))&1;
        bool source=mode==2 ? ((data>>p)&1) :
            ((en>>p)&1) ? ((sr>>p)&1) : ((data>>((bit+rotate)%8))&1);
        bool value=op==0 ? source : op==1 ? source&&old : op==2 ? source||old : source!=old;
        if(mode==1 || !((mask>>bit)&1)) value=old;
        if(value) result |= uint32_t(1)<<(p*8+bit);
    }
    return result;
}
static uint8_t reference_compare(uint32_t word,unsigned color,unsigned care) {
    unsigned result=0;
    for(unsigned pixel=0;pixel<8;pixel++) {
        unsigned actual=0;
        for(unsigned plane=0;plane<4;plane++) actual|=((word>>(8*plane+pixel))&1)<<plane;
        if((actual&care)==(color&care)) result|=1<<pixel;
    }
    return uint8_t(result);
}
struct Lab {
    VerilatedContext context;
    Vpalim_pega1a_frontend d{&context};
    std::array<uint32_t,65536> ram{};
    uint64_t ticks=0, commands=0, reads=0, writes=0;
    bool pending=false, pending_error=false, fault_next=false;
    uint32_t reply=0;
    unsigned remaining=0, response_delay=0, request_delay=0;
    bool held=false;
    uint64_t held_key=0;
    void drive() {
        d.vram_ready=!pending && request_delay==0;
        d.vram_rsp_valid=pending && remaining==0;
        d.vram_rdata=reply; d.vram_error=pending_error;
        d.clk=0; d.eval();
    }
    void cycle() {
        drive();
        bool take=d.vram_valid && d.vram_ready;
        bool consume=d.vram_rsp_valid && d.vram_rsp_ready;
        uint64_t key=uint64_t(d.vram_address)|(uint64_t(d.vram_write)<<16)|
            (uint64_t(d.vram_be)<<17)|(uint64_t(d.vram_wdata)<<21);
        if(d.vram_valid && !d.vram_ready) {
            if(held) need(key==held_key,"VRAM request changed while backpressured");
            held=true; held_key=key;
        } else if(take) {
            if(held) need(key==held_key,"VRAM request changed at acceptance");
            held=false;
        }
        bool wr=d.vram_write; unsigned address=d.vram_address, be=d.vram_be;
        uint32_t data=d.vram_wdata;
        d.clk=1; d.eval(); context.timeInc(1);
        if(consume) pending=false;
        else if(pending && remaining) --remaining;
        if(request_delay) --request_delay;
        if(take) {
            need(!pending,"more than one outstanding VRAM transaction");
            ++commands; pending=true; pending_error=fault_next; fault_next=false;
            remaining=response_delay; reply=ram[address];
            if(wr) {
                ++writes;
                if(!pending_error) for(unsigned p=0;p<4;p++) if((be>>p)&1)
                    ram[address]=(ram[address]&~(uint32_t(255)<<(p*8)))|(data&(uint32_t(255)<<(p*8)));
            } else ++reads;
        }
        ++ticks; context.timeInc(1); drive();
    }
    Lab() {
        d.enabled=1; d.io_rsp_ready=0; d.cpu_rsp_ready=0;
        d.reset=1; cycle(); d.reset=0; drive();
    }
    unsigned io(bool write,unsigned port,unsigned value=0,unsigned stall=0) {
        d.io_valid=1; d.io_write=write; d.io_port=port; d.io_wdata=value;
        drive(); need(d.io_ready,"I/O request unexpectedly blocked"); cycle(); d.io_valid=0; drive();
        need(d.io_rsp_valid,"missing I/O reply");
        unsigned out=d.io_rdata|(unsigned(d.io_claimed)<<8);
        for(unsigned i=0;i<stall;i++) {
            cycle(); need(d.io_rsp_valid && (d.io_rdata|(unsigned(d.io_claimed)<<8))==out && !d.io_ready,
                "I/O response lost, changed or repeated while stalled");
        }
        d.io_rsp_ready=1; cycle(); d.io_rsp_ready=0; return out;
    }
    void wr(unsigned port,unsigned value) {need(io(true,port,value)&256,"unclaimed register write");}
    unsigned rd(unsigned port,unsigned stall=0) {return io(false,port,0,stall);}
    void seq(unsigned index,unsigned value) {wr(0x3c4,index); wr(0x3c5,value);}
    void gfx(unsigned index,unsigned value) {wr(0x3ce,index); wr(0x3cf,value);}
    void attr(unsigned index,unsigned value) {rd((d.misc_output&1)?0x3da:0x3ba);wr(0x3c0,index);wr(0x3c0,value);}
    void extended(unsigned value) {
        unsigned mode=(d.misc_output&1)?0x3d8:0x3b8;
        rd(mode);rd(mode);wr(mode+3,value);
    }
    unsigned seq_value(unsigned index) {return (uint64_t(d.sequencer_regs)>>(8*index))&255;}
    unsigned gfx_value(unsigned index) {return (d.graphics_regs[index/4]>>(8*(index%4)))&255;}
    unsigned attr_value(unsigned index) {return (d.attribute_regs[index/4]>>(8*(index%4)))&255;}
    unsigned crtc_value(unsigned index) {return (d.crtc_regs[index/4]>>(8*(index%4)))&255;}
    void configure() {
        wr(0x3c2,3); extended(0); seq(4,6);seq(2,15);
        gfx(0,0);gfx(1,0);gfx(2,0);gfx(3,0);gfx(4,0);gfx(5,0);gfx(6,4);gfx(7,15);gfx(8,255);
        need(d.planar_mode_ready,"unchained mode not admitted");
    }
    unsigned memory(bool write,unsigned address,unsigned value=0,unsigned stall=0) {
        d.cpu_valid=1;d.cpu_write=write;d.plane_offset=address;d.cpu_wdata=value;
        drive();need(d.cpu_ready,"CPU request unexpectedly blocked");cycle();d.cpu_valid=0;
        for(unsigned timeout=0;!d.cpu_rsp_valid;timeout++) {need(timeout<500,"CPU/VRAM timeout");cycle();}
        unsigned out=d.cpu_rdata|(unsigned(d.cpu_error)<<8);
        uint64_t count=commands;
        for(unsigned i=0;i<stall;i++) {
            cycle();need(d.cpu_rsp_valid && (d.cpu_rdata|(unsigned(d.cpu_error)<<8))==out &&
                commands==count && !d.cpu_ready,"CPU response duplicated or unstable under stall");
        }
        d.cpu_rsp_ready=1;cycle();d.cpu_rsp_ready=0;return out;
    }
};
static void registers(Lab& l) {
    need(!l.d.planar_mode_ready,"reset must not advertise supported memory configuration");
    const unsigned sm[5]={0,15,15,15,6};
    const unsigned gm[9]={15,15,15,31,7,43,14,15,255};
    for(unsigned value=0;value<256;value++) {
        for(unsigned i=0;i<8;i++) {l.seq(i,value);if(i<5)need(l.seq_value(i)==(value&sm[i]),"sequencer mask/index0 policy");cases++;}
        for(unsigned i=0;i<16;i++) {l.gfx(i,value);if(i<9)need(l.gfx_value(i)==(value&gm[i]),"graphics register mask");cases++;}
    }
    l.wr(0x3c2,3);l.extended(0);
    for(unsigned i=0;i<20;i++)for(unsigned value=0;value<256;value++) {
        l.attr(i,value);unsigned mask=(i<16 || i==17 || i==18)?63:15;
        need(l.attr_value(i)==(value&mask),"attribute index/data and mask");cases++;
    }
    // All ten address bits, in both banks. No generic VGA readback added.
    for(unsigned color=0;color<2;color++) {
        l.wr(0x3c2,2|color);l.extended(0);
        for(unsigned port=0;port<1024;port++) {
            unsigned out=l.rd(port);
            bool claim=port==0x3c2 || port==(color?0x3d8:0x3b8) || port==(color?0x3da:0x3ba);
            need(bool(out&256)==claim,"I/O read decode/ownership matrix");cases++;
        }
    }
    l.wr(0x3c2,3);
    for(unsigned sw=0;sw<16;sw++)for(unsigned select=0;select<4;select++)for(unsigned irq=0;irq<2;irq++) {
        l.d.switches_on=sw;l.d.irq_pending=irq;l.wr(0x3c2,3|(select<<2));
        need(l.rd(0x3c2)==(256|(irq<<7)|((!((sw>>(3-select))&1))<<4)),"switch sense/IRQ status");cases++;
    }
    l.wr(0x3c2,3);l.d.beam_status=0xa5;
    need(l.rd(0x3da,9)==0x1a5,"beam status is accepted snapshot");
    l.wr(0x3c0,0x21);need(l.d.attribute_data_phase && l.d.palette_address_source,"attribute address phase");
    l.rd(0x3ba);need(l.d.attribute_data_phase,"inactive bank must not reset attribute phase");
    l.rd(0x3da);need(!l.d.attribute_data_phase,"active status must reset attribute phase");
    l.extended(0);l.wr(0x3db,0xff);need(l.d.extended_mode==0,"protected extended write without key");
    l.rd(0x3d8);l.wr(0x3db,0xff);need(l.d.extended_mode==0,"one read must not unlock");
    l.rd(0x3d8);l.rd(0x278);l.rd(0x3d8);l.wr(0x3db,0xff);
    need(l.d.extended_mode==0,"intervening unclaimed access must cancel unlock candidate");
    l.rd(0x3d8);l.rd(0x3b8);l.wr(0x3db,0xff);
    need(l.d.extended_mode==0,"wrong bank must not complete key");
    l.extended(0x30);need(l.d.extended_mode==0x30,"documented two-read unlock");
    l.wr(0x3db,0);need(l.d.extended_mode==0x30,"key consumed after write");
    unsigned palette=l.attr_value(2),border=l.attr_value(17);
    l.attr(2,palette^63);l.attr(17,border^63);
    need(l.attr_value(2)==palette && l.attr_value(17)==border,"palette/overscan protection");
    l.attr(16,11);need(l.attr_value(16)==11,"palette lock must not lock mode register");
    for(unsigned i=0;i<25;i++) {
        unsigned old=l.crtc_value(i);l.wr(0x3d4,i);l.wr(0x3d5,0x80+i);
        need(l.crtc_value(i)==(i<8?old:0x80+i),"timing-only CRTC lock");cases++;
    }
    l.extended(0x40);l.wr(0x3d4,14);l.wr(0x3d5,0x12);
    need(l.rd(0x3d5)==0x112,"legacy cursor readback");
    l.d.lightpen_address=0x3456;l.wr(0x3d4,16);l.wr(0x3d5,255);
    need(l.rd(0x3d5)==0x134,"legacy lightpen high read-only");
    l.wr(0x3d4,17);need(l.rd(0x3d5)==0x156,"legacy lightpen low");
    unsigned crtc_guard=l.crtc_value(0);
    for(unsigned index=25;index<32;index++) {
        l.wr(0x3d4,index);l.wr(0x3d5,255);
        need(l.crtc_value(0)==crtc_guard && l.rd(0x3d5)==255,"invalid CRTC indices must not alias storage");
    }
    l.wr(0x3bf,255);l.wr(0x3dd,255);need(l.d.hercules_control==3 && l.d.plantronics_control==0x70,"special control masks");
    l.d.enabled=0;unsigned old=l.d.misc_output;
    need(l.io(true,0x3c2,0)==255 && l.rd(0x3c2)==255 && l.d.misc_output==old,"disabled IGA must not claim or change registers");
    l.d.enabled=1;l.configure();
}
static void full_memory(Lab& l) {
    // Exercise every physical byte through CPU writes/reads, not fixture preload.
    for(unsigned p=0;p<4;p++) {
        l.seq(2,1<<p);
        for(unsigned a=0;a<65536;a++) need(l.memory(true,a,(pattern(a)>>(8*p))&255)==0,"full VRAM write");
    }
    for(unsigned p=0;p<4;p++) {
        l.gfx(4,p);
        for(unsigned a=0;a<65536;a++) {
            need(l.memory(false,a)==((pattern(a)>>(8*p))&255),"full 256KiB address/plane integrity");
            need(l.d.read_latches==pattern(a),"read fills all four latches");cases++;
        }
    }
    l.seq(2,15);l.gfx(4,0);
}
static void datapath(Lab& l) {
    for(unsigned mode: {0u,2u})for(unsigned data=0;data<256;data++)
    for(unsigned rotate=0;rotate<8;rotate++)for(unsigned op=0;op<4;op++) {
        unsigned sr=(data>>4)^rotate,en=(data^rotate)&15,map=(data+rotate+op)&15;
        unsigned mask=(data*73u+op*55u+rotate)&255;
        uint32_t latch=pattern(data+rotate*256u,op),destination=~latch;
        l.ram[0x1234]=latch;l.ram[0xabcd]=destination;
        l.gfx(5,0);need(l.memory(false,0x1234)==(latch&255),"latch seed via CPU read");
        l.gfx(0,sr);l.gfx(1,en);l.gfx(3,(op<<3)|rotate);l.gfx(5,mode);l.gfx(8,mask);l.seq(2,map);
        uint32_t expected=reference_write(latch,data,mode,sr,en,rotate,op,mask);
        for(unsigned p=0;p<4;p++)if(!((map>>p)&1))expected=(expected&~(uint32_t(255)<<(8*p)))|(destination&(uint32_t(255)<<(8*p)));
        uint64_t before=l.commands;
        need(l.memory(true,0xabcd,data)==0,"datapath write acknowledged");
        need(l.commands==before+1,"write must not implicitly reload processor latches");
        need(l.ram[0xabcd]==expected,"pixel oracle: write mode/rotate/ALU/set-reset/mask");
        need(l.d.read_latches==latch,"writes must preserve processor read latches");cases++;
    }
    l.configure();l.ram[7]=0x12345678;l.memory(false,7);l.ram[8]=0xdeadbeef;
    l.gfx(5,1);l.gfx(8,0);l.gfx(3,31);need(l.memory(true,8,0)==0 && l.ram[8]==0x12345678,
        "mode1 copies last read, ignoring CPU/rotate/ALU/bitmask");
    for(unsigned care=0;care<16;care++)for(unsigned color=0;color<16;color++)for(unsigned salt=0;salt<16;salt++) {
        uint32_t word=pattern(salt*1703u,color);l.ram[19]=word;
        l.gfx(2,color);l.gfx(7,care);l.gfx(5,8);
        need(l.memory(false,19)==reference_compare(word,color,care),"read compare independent per-pixel oracle");cases++;
    }
    l.configure();l.gfx(4,4);uint32_t word=l.ram[11];
    need(l.memory(false,11)==255 && l.d.read_latches==word,"documented read-map bit2 selects no plane");
}
static void transport(Lab& l) {
    l.configure();
    for(unsigned request_wait: {0u,1u,7u,47u})for(unsigned delay: {0u,1u,17u,93u}) {
        l.request_delay=request_wait;l.response_delay=delay;l.ram[100]=0x17b1c353;
        need(l.memory(false,100,0,23)==0x53,"delayed read/held response");
        l.request_delay=request_wait;need(l.memory(true,101,0xe2,19)==0 && l.ram[101]==0xe2e2e2e2,
            "delayed write exactly once");cases++;
    }
    l.response_delay=0;
    // Change programming while a read is outstanding: reply uses accepted config.
    l.gfx(4,0);l.ram[777]=0x76543210;l.response_delay=70;
    l.d.cpu_valid=1;l.d.cpu_write=0;l.d.plane_offset=777;l.cycle();l.d.cpu_valid=0;
    l.gfx(4,3);l.gfx(5,8);l.gfx(2,15);l.gfx(7,0);
    while(!l.d.cpu_rsp_valid)l.cycle();
    need(l.d.cpu_rdata==0x10 && !l.d.cpu_error,"in-flight read snapshots configuration");
    l.d.cpu_rsp_ready=1;l.cycle();l.d.cpu_rsp_ready=0;l.response_delay=0;
    // Register changes must not change a queued write's payload or byte enables.
    l.configure();uint32_t captured=0x55aaa55a,destination=0x89abcdef;
    l.ram[222]=captured;l.memory(false,222);l.ram[223]=destination;
    l.seq(2,5);l.gfx(3,26);l.gfx(8,0x3c);
    uint32_t expected=reference_write(captured,0x69,0,0,0,2,3,0x3c);
    expected=(expected&0x00ff00ff)|(destination&0xff00ff00);
    l.request_delay=70;l.d.cpu_valid=1;l.d.cpu_write=1;l.d.plane_offset=223;l.d.cpu_wdata=0x69;
    l.cycle();l.d.cpu_valid=0;l.gfx(8,0);l.seq(2,0);l.gfx(0,15);l.gfx(1,15);l.gfx(3,0);
    for(unsigned timeout=0;!l.d.cpu_rsp_valid;timeout++){need(timeout<500,"queued write timeout");l.cycle();}
    need(!l.d.cpu_error && l.ram[223]==expected,"in-flight write snapshots mask/data/ALU configuration");
    l.d.cpu_rsp_ready=1;l.cycle();l.d.cpu_rsp_ready=0;
    l.configure();uint32_t latch=l.d.read_latches;
    l.fault_next=true;need(l.memory(false,7,0,9)==511 && l.d.read_latches==latch,"failed read preserves latches");
    uint32_t old=l.ram[21];l.fault_next=true;
    need(l.memory(true,21,0x77)==511 && l.ram[21]==old,"backend error propagated");
    uint64_t count=l.commands;l.gfx(5,3);
    need(l.memory(true,21,0xa5)==511 && l.commands==count,"EGA illegal write3 must not mutate VRAM");
    l.configure();l.extended(0x40);count=l.commands;
    need(l.memory(false,21)==511 && l.commands==count,"unimplemented special mapper must reject explicitly");
    l.extended(0);l.seq(4,2);count=l.commands;
    need(l.memory(true,21,0)==511 && l.commands==count,"odd/even must not silently use planar offset");
    l.configure();l.gfx(6,6);count=l.commands;
    need(l.memory(false,21)==511 && l.commands==count,"chained addressing deferred explicitly");
    l.configure();l.wr(0x3c2,1);count=l.commands;
    need(l.memory(false,21)==511 && l.commands==count,"disabled CPU display RAM must not transact");
    l.configure();l.d.enabled=0;count=l.commands;
    need(l.memory(false,21)==511 && l.commands==count,"disabled IGA must not transact VRAM");l.d.enabled=1;
    // Coordinated cold reset cancels port state, never clears external VRAM.
    uint32_t retained=l.ram[21];l.pending=false;l.held=false;l.d.reset=1;l.cycle();l.d.reset=0;l.drive();
    need(!l.d.cpu_rsp_valid && !l.d.io_rsp_valid && l.d.read_latches==0 && l.ram[21]==retained,
        "cold reset interface policy and external VRAM retention");
    for(unsigned delay: {0u,1u,41u}) {
        l.configure();l.response_delay=delay;
        l.d.cpu_valid=1;l.d.cpu_write=0;l.d.plane_offset=21;l.cycle();l.d.cpu_valid=0;
        l.cycle(); // Request is accepted into the separately reset backend.
        l.pending=false;l.held=false;l.d.reset=1;l.cycle();l.d.reset=0;l.drive();
        need(!l.d.cpu_rsp_valid && l.d.cpu_ready && l.d.read_latches==0 && l.ram[21]==retained,
            "coordinated cold reset cancels outstanding read without fabricated reply");
        l.configure();need(l.memory(false,21)==(retained&255),"first post-reset request remains independent");cases++;
    }
}
int main() {
    try {
        Lab lab;registers(lab);full_memory(lab);datapath(lab);transport(lab);
        std::cout<<"{\"passed\":true,\"cases\":"<<cases<<",\"checks\":"<<checks
            <<",\"modeled_VRAM_bytes_exercised\":262144,\"memory_commands\":"<<lab.commands
            <<",\"memory_reads\":"<<lab.reads<<",\"memory_writes\":"<<lab.writes
            <<",\"service_ticks\":"<<lab.ticks<<"}\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<"PEGA1A_CHECK_FAILED: "<<error.what()<<"\n";return 2;
    }
}
