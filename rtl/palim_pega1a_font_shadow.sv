// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Font shadow (FONT_CACHE=0): a copy of the four 8 KiB font maps of planes 2
// and 3 (64 KiB in all). Every accepted video memory write reaches this tap
// after the ALU and plane masks, so the copy stays coherent; video memory
// remains the authoritative 256 KiB store and keeps the unused 8 KiB gap
// after each map. Reset does not erase the font contents. Accepted writes
// always complete: the memory interface has no error channel.
module palim_pega1a_font_shadow (
 input wire clk,reset,
 input wire write_valid,input wire [15:0] write_address,
 input wire [31:0] write_data,input wire [3:0] write_planes,
 input wire read_valid,input wire [15:0] read_address,
 output reg read_rsp_valid,output reg [15:0] read_data
);
 reg [7:0] plane2[0:32767],plane3[0:32767];
 wire [14:0] wa={write_address[15:14],write_address[12:0]};
 wire [14:0] ra={read_address[15:14],read_address[12:0]};
 always @(posedge clk)begin
  if(write_valid && !write_address[13])begin
   if(write_planes[2])plane2[wa]<=write_data[23:16];
   if(write_planes[3])plane3[wa]<=write_data[31:24];
  end
  // Registered read permits the byte-wide dual-port embedded RAM inference.
  if(read_valid)read_data<={plane3[ra],plane2[ra]};
  read_rsp_valid<=read_valid && !reset;
 end
endmodule
