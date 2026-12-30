// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Character cell position: splits a dot position into column and dot for
// the 8, 9, 16 and 18 dot cell widths, with constant dividers only.
module palim_pega1a_cells(
 input wire [12:0] position,input wire [4:0] width,
 output reg [12:0] column,output reg [4:0] dot
);
 // ceil(2^16/9) gives exact floor division for every 13-bit unsigned input.
 // sim/palim_pega1a_cells_test.cpp checks all 8192 positions and four widths.
 wire [28:0] product=position*16'd7282;
 wire [12:0] q9=product[28:16];
 wire [4:0] r9=5'(position-((q9<<3)+q9));
 always @* begin
  case(width)
   9:begin column=q9;dot=r9;end
   16:begin column=position>>4;dot={1'b0,position[3:0]};end
   18:begin column=q9>>1;dot=r9+(q9[0] ? 5'd9:5'd0);end
   default:begin column=position>>3;dot={2'b0,position[2:0]};end
  endcase
 end
endmodule
