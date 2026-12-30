// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Font cache (FONT_CACHE=1): two ways per character code, each holding the
// 32 glyph rows of planes 2 and 3 for one of the four font maps, tagged by
// map. Video memory stays the authoritative copy: misses are refilled
// through the scan port, and accepted plane 2/3 writes are written through
// into a matching or newly allocated way. A valid bit per row and plane lets
// a write allocate a way without inventing the bytes of the other plane.
// The IGA holds both sides of the CPU video memory handshake while the cache
// is not ready for a write.
module palim_pega1a_font_cache (
 input wire clk,reset,
 input wire write_valid,output wire write_ready,input wire [15:0] write_address,
 input wire [31:0] write_data,input wire [3:0] write_planes,
 input wire read_valid,input wire [15:0] read_address,input wire [1:0] read_planes,
 output reg read_rsp_valid,output reg [15:0] read_data,
 output wire mem_valid,input wire mem_ready,output wire [15:0] mem_address,
 input wire mem_rsp_valid,input wire [31:0] mem_rdata
);
 reg [15:0] data0[0:8191],data1[0:8191];
 // Tag, map and row/plane valid mask of each way are kept in block RAM. After
 // reset both metadata banks are cleared before any request is served; the
 // glyph data RAMs and video memory keep their contents.
 reg [66:0] meta0[0:255],meta1[0:255];
 reg clearing=1'b1;reg [7:0] clear_index=0;
 reg [15:0] q0,q1;
 reg [66:0] m0,m1;
 reg [15:0] address,pending_address;
 reg [1:0] lanes,pending_planes;
 reg [15:0] written;
 reg pending,writing,way,replace_way;
 reg [2:0] state;
 localparam IDLE=0,LOOKUP=1,CHECK=2,REQUEST=3,WAIT_REPLY=4,COMMIT=5;
 wire [7:0] character=address[12:5];
 wire [12:0] row_address=address[12:0];
 wire [1:0] map=address[15:14];
 wire match0=m0[66] && m0[65:64]==map;
 wire match1=m1[66] && m1[65:64]==map;
 wire [63:0] mask0=match0 ? m0[63:0]:64'b0;
 wire [63:0] mask1=match1 ? m1[63:0]:64'b0;
 wire [5:0] lane_index={address[4:0],1'b0};
 wire hit0=match0 && (mask0[lane_index +:2] & lanes)==lanes;
 wire hit1=match1 && (mask1[lane_index +:2] & lanes)==lanes;
 wire chosen=match0 ? 1'b0:match1 ? 1'b1:!m0[66] ? 1'b0:!m1[66] ? 1'b1:replace_way;
 wire [63:0] old_mask=way ? mask1:mask0;
 wire [63:0] new_mask=old_mask | ({62'b0,lanes}<<lane_index);
 assign write_ready=state==IDLE && !pending && !read_valid && !reset && !clearing;
 assign mem_valid=state==REQUEST && !reset && !clearing;
 assign mem_address=address;
 // Each way reads in LOOKUP and writes in COMMIT; metadata clear and
 // normal writes share one address and one write statement per block.
 wire lookup=!reset && !clearing && state==LOOKUP;
 wire commit=!reset && !clearing && state==COMMIT;
 wire clear_meta=!reset && clearing;
 wire [7:0] metadata_address=clearing ? clear_index:character;
 wire [66:0] metadata_data=clearing ? 67'd0:{1'b1,map,new_mask};
 always @(posedge clk)begin
  if(commit && !way)data0[row_address]<={lanes[1] ? written[15:8]:q0[15:8],lanes[0] ? written[7:0]:q0[7:0]};
  else if(lookup)q0<=data0[row_address];
  if(commit && way)data1[row_address]<={lanes[1] ? written[15:8]:q1[15:8],lanes[0] ? written[7:0]:q1[7:0]};
  else if(lookup)q1<=data1[row_address];
  if(clear_meta || (commit && !way))meta0[metadata_address]<=metadata_data;
  else if(lookup)m0<=meta0[metadata_address];
  if(clear_meta || (commit && way))meta1[metadata_address]<=metadata_data;
  else if(lookup)m1<=meta1[metadata_address];
 end
 always @(posedge clk)begin
  read_rsp_valid<=0;
  if(reset)begin
   clearing<=1;clear_index<=0;state<=IDLE;pending<=0;address<=0;
   pending_address<=0;pending_planes<=0;lanes<=0;written<=0;
   writing<=0;way<=0;replace_way<=0;read_data<=0;
  end else begin
   // Renderer pulses once, then waits. Finish any accepted write first.
   if(read_valid)begin pending<=1;pending_address<=read_address;pending_planes<=read_planes;end
   if(clearing)begin
    if(clear_index==255)clearing<=0;else clear_index<=clear_index+1'b1;
   end else case(state)
    IDLE:if(pending)begin
      address<=pending_address;lanes<=pending_planes;pending<=0;writing<=0;state<=LOOKUP;
     end else if(write_valid && write_ready && !write_address[13] && |write_planes[3:2])begin
      address<=write_address;lanes<=write_planes[3:2];written<=write_data[31:16];writing<=1;state<=LOOKUP;
     end
    LOOKUP:begin
     state<=CHECK;
    end
    CHECK:begin
     way<=chosen;
     if(writing)state<=COMMIT;
     else if(hit0 || hit1)begin read_data<=hit0 ? q0:q1;read_rsp_valid<=1;state<=IDLE;end
     else state<=REQUEST;
    end
    REQUEST:if(mem_ready)state<=WAIT_REPLY;
    WAIT_REPLY:if(mem_rsp_valid)begin written<=mem_rdata[31:16];lanes<=3;state<=COMMIT;end
    COMMIT:begin
     replace_way<=!way;
     if(!writing)begin read_data<=written;read_rsp_valid<=1;end
     state<=IDLE;
    end
    default:state<=IDLE;
   endcase
  end
 end
endmodule
