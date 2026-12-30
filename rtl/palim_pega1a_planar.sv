// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// EGA planar datapath: read latches, write modes 0-2, rotate, set/reset,
// logical operation, bit mask and colour compare. Memory timing is not
// modelled after the PEGA1A. Write mode 3 is answered with an error.
// Address is a decoded plane offset, not a PC CPU address.
// VRAM word: byte0=plane0, byte1=plane1, byte2=plane2, byte3=plane3.
// No framebuffer is instantiated here. One outstanding external-memory command.
module palim_pega1a_planar (
    input wire clk, reset,
    input wire valid, output wire ready,
    input wire write, input wire [15:0] address, input wire [7:0] wdata,
    input wire supported_mode,
    input wire [3:0] map_mask, set_reset, enable_set_reset,
    input wire [2:0] rotate_count, read_select,
    input wire [1:0] logical_op, write_mode,
    input wire read_compare,
    input wire [3:0] compare_color, compare_enable,
    input wire [7:0] bit_mask,
    output reg rsp_valid, input wire rsp_ready,
    output reg [7:0] rdata, output reg error,
    output wire vram_valid, input wire vram_ready,
    output reg vram_write, output reg [15:0] vram_address,
    output reg [31:0] vram_wdata, output reg [3:0] vram_be,
    input wire vram_rsp_valid, output wire vram_rsp_ready,
    input wire [31:0] vram_rdata, input wire vram_error,
    output reg [31:0] read_latches
);
    localparam [1:0] IDLE=0, REQUEST=1, WAIT_REPLY=2;
    reg [1:0] state;
    reg saved_compare;
    reg [2:0] saved_select;
    reg [3:0] saved_color, saved_compare_enable;
    wire accept=valid && ready;
    assign ready=state==IDLE && !rsp_valid && !reset;
    assign vram_valid=state==REQUEST && !reset;
    assign vram_rsp_ready=state==WAIT_REPLY && !reset;
    wire [15:0] doubled={wdata,wdata};
    wire [7:0] rotated=8'(doubled >> rotate_count);
    reg [31:0] write_value;
    reg [7:0] plane_value, plane_latch, alu_value;
    always @* begin
        write_value=0; plane_value=0; plane_latch=0; alu_value=0;
        for(integer n=0;n<4;n=n+1) begin
            plane_latch=read_latches[n*8 +: 8];
            if(write_mode==2) plane_value={8{wdata[n]}};
            else if(enable_set_reset[n]) plane_value={8{set_reset[n]}};
            else plane_value=rotated;
            case(logical_op)
                0: alu_value=plane_value;
                1: alu_value=plane_value & plane_latch;
                2: alu_value=plane_value | plane_latch;
                3: alu_value=plane_value ^ plane_latch;
            endcase
            if(write_mode==1) write_value[n*8 +: 8]=plane_latch;
            else write_value[n*8 +: 8]=(alu_value & bit_mask) | (plane_latch & ~bit_mask);
        end
    end
    reg [7:0] comparison;
    always @* begin
        comparison=8'hff;
        for(integer n=0;n<4;n=n+1)
            if(saved_compare_enable[n])
                comparison=comparison & ~(vram_rdata[n*8 +: 8] ^ {8{saved_color[n]}});
    end
    always @(posedge clk) begin
        if(reset) begin
            state<=IDLE; rsp_valid<=0; rdata<=0; error<=0; read_latches<=0;
            vram_write<=0; vram_address<=0; vram_wdata<=0; vram_be<=0;
            saved_compare<=0; saved_select<=0; saved_color<=0; saved_compare_enable<=0;
        end else begin
            if(rsp_valid && rsp_ready) rsp_valid<=0;
            case(state)
                IDLE: if(accept) begin
                    rdata<=0; error<=0;
                    if(!supported_mode || (write && write_mode==3)) begin
                        rsp_valid<=1; rdata<=8'hff; error<=1;
                    end else begin
                        vram_write<=write; vram_address<=address;
                        vram_wdata<=write_value; vram_be<=write ? map_mask:4'hf;
                        saved_compare<=read_compare; saved_select<=read_select;
                        saved_color<=compare_color; saved_compare_enable<=compare_enable;
                        state<=REQUEST;
                    end
                end
                REQUEST: if(vram_ready) state<=WAIT_REPLY;
                WAIT_REPLY: if(vram_rsp_valid) begin
                    state<=IDLE; rsp_valid<=1; error<=vram_error;
                    if(vram_error) rdata<=8'hff;
                    else if(!vram_write) begin
                        read_latches<=vram_rdata;
                        if(saved_compare) rdata<=comparison;
                        else if(saved_select[2]) rdata<=8'hff;
                        else rdata<=vram_rdata[saved_select[1:0]*8 +: 8];
                    end
                end
                default: state<=IDLE;
            endcase
        end
    end
endmodule
