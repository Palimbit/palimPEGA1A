// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// PEGA1A register file: sequencer, graphics, attribute and CRTC registers,
// the extended mode register with its unlock sequence, and the CGA, MDA,
// Hercules and Plantronics compatibility registers. See
// docs/pega1a-first-stage.md and docs/pega1a-register-fidelity.md.
// Single service clock; beam/IRQ/light-pen inputs must already be synchronous.
// Reset values are deterministic FPGA policy, not measured PEGA1A power-up data.
module palim_pega1a_registers (
    input wire clk, reset, enabled,
    input wire valid, output wire ready,
    input wire write, input wire [9:0] port, input wire [7:0] wdata,
    output reg rsp_valid, input wire rsp_ready,
    output reg [7:0] rdata, output reg claimed,
    input wire [3:0] switches_on,
    input wire irq_pending, input wire [7:0] beam_status,
    input wire [15:0] lightpen_address,
    output reg [7:0] misc_output, extended_mode,
    output reg [7:0] hercules_control, plantronics_control,
    output reg [7:0] color_mode, mono_mode, color_select,
    output wire [39:0] sequencer_regs,
    output wire [71:0] graphics_regs,
    output wire [159:0] attribute_regs,
    output wire [199:0] crtc_regs,
    output reg attribute_data_phase,
    output reg palette_address_source,
    output wire [4:0] attribute_index_probe,
    output wire [1:0] unlock_probe
);
    reg [7:0] seq [0:4];
    reg [7:0] gfx [0:8];
    reg [7:0] attr [0:19];
    reg [7:0] crtc [0:24];
    reg [2:0] seq_index;
    reg [3:0] gfx_index;
    reg [4:0] attr_index, crtc_index;
    reg [1:0] unlock_count;
    wire color_address = misc_output[0];
    wire crtc_bank = port[9:4] == (color_address ? 6'h3d : 6'h3b);
    wire crtc_address = crtc_bank && !port[3] && !port[0];
    wire crtc_data = crtc_bank && !port[3] && port[0];
    wire selected_status = crtc_bank && port[3:0] == 4'ha;
    wire selected_mode = crtc_bank && port[3:0] == 4'h8;
    wire selected_extended = crtc_bank && port[3:0] == 4'hb;
    wire palette_locked = extended_mode[5];
    wire timing_locked = extended_mode[4];
    wire accept = valid && ready;
    assign ready = !rsp_valid && !reset;
    assign attribute_index_probe = attr_index;
    assign unlock_probe = unlock_count;
    genvar g;
    generate
        for (g=0; g<5; g=g+1) begin: export_seq
            assign sequencer_regs[g*8 +: 8] = seq[g];
        end
        for (g=0; g<9; g=g+1) begin: export_gfx
            assign graphics_regs[g*8 +: 8] = gfx[g];
        end
        for (g=0; g<20; g=g+1) begin: export_attr
            assign attribute_regs[g*8 +: 8] = attr[g];
        end
        for (g=0; g<25; g=g+1) begin: export_crtc
            assign crtc_regs[g*8 +: 8] = crtc[g];
        end
    endgenerate
    function automatic [7:0] seq_mask(input [2:0] index);
        case(index)
            1: seq_mask=8'h0f;
            2: seq_mask=8'h0f;
            3: seq_mask=8'h0f;
            4: seq_mask=8'h06;
            default: seq_mask=0; // PC1640 TR: sequencer reset index0 unimplemented.
        endcase
    endfunction
    function automatic [7:0] gfx_mask(input [3:0] index);
        case(index)
            0,1,2,7: gfx_mask=8'h0f;
            3: gfx_mask=8'h1f;
            4: gfx_mask=8'h07; // TR explicitly documents read-select bit2.
            5: gfx_mask=8'h2b;
            6: gfx_mask=8'h0e;
            8: gfx_mask=8'hff;
            default: gfx_mask=0;
        endcase
    endfunction
    function automatic [7:0] attr_mask(input [4:0] index);
        if(index<16 || index==17) attr_mask=8'h3f;
        else if(index==18) attr_mask=8'h3f;
        else attr_mask=8'h0f;
    endfunction
    integer i;
    always @(posedge clk) begin
        if(reset) begin
            rsp_valid<=0; rdata<=8'hff; claimed<=0;
            misc_output<=0; extended_mode<=0;
            hercules_control<=0; plantronics_control<=0;
            color_mode<=0; mono_mode<=0; color_select<=0;
            seq_index<=0; gfx_index<=0; attr_index<=0; crtc_index<=0;
            unlock_count<=0; attribute_data_phase<=0; palette_address_source<=0;
            for(i=0;i<5;i=i+1) seq[i]<=0;
            for(i=0;i<9;i=i+1) gfx[i]<=0;
            for(i=0;i<20;i=i+1) attr[i]<=0;
            for(i=0;i<25;i=i+1) crtc[i]<=0;
        end else begin
            if(rsp_valid && rsp_ready) rsp_valid<=0;
            if(accept) begin
                rsp_valid<=1; rdata<=8'hff; claimed<=0;
                // Policy: only a consecutive selected-bank read/read/write sequence
                // unlocks one extended write. Even an unclaimed observed I/O cancels.
                unlock_count<=0;
                if(enabled) begin
                    if(!write) begin
                        if(selected_mode) begin
                            claimed<=1;
                            if(unlock_count!=2) unlock_count<=unlock_count+1'b1;
                            else unlock_count<=2;
                        end else if(selected_status) begin
                            claimed<=1; rdata<=beam_status;
                            attribute_data_phase<=0;
                        end else if(port==10'h3c2) begin
                            claimed<=1;
                            rdata<={irq_pending,2'b00,!switches_on[~misc_output[3:2]],4'b0000};
                        end else if(crtc_data && extended_mode[6]) begin
                            // 6845-compatible readable cursor and light-pen registers.
                            if(crtc_index==14 || crtc_index==15) begin
                                claimed<=1; rdata<=crtc[crtc_index];
                            end else if(crtc_index==16) begin
                                claimed<=1; rdata<=lightpen_address[15:8];
                            end else if(crtc_index==17) begin
                                claimed<=1; rdata<=lightpen_address[7:0];
                            end
                        end
                    end else begin
                        if(crtc_address) begin
                            claimed<=1; crtc_index<=wdata[4:0];
                        end else if(crtc_data) begin
                            claimed<=1;
                            // TR 1.11.5.4: MC6845 indices above 11h have no
                            // effect; preserve the inaccessible EGA state.
                            if(crtc_index<(extended_mode[6] ? 5'd18:5'd25) && !(timing_locked && crtc_index<8) &&
                               !(extended_mode[6] && (crtc_index==16 || crtc_index==17)))
                                crtc[crtc_index]<=wdata;
                        end else if(selected_extended) begin
                            claimed<=1;
                            if(unlock_count==2) extended_mode<=wdata;
                        end else if(selected_mode) begin
                            claimed<=1;
                            if(color_address) color_mode<=wdata;
                            else mono_mode<=wdata;
                        end else case(port)
                            10'h3c2: begin claimed<=1; misc_output<=wdata; end
                            10'h3c4: begin claimed<=1; seq_index<=wdata[2:0]; end
                            10'h3c5: begin
                                claimed<=1;
                                if(seq_index>0 && seq_index<5)
                                    seq[seq_index]<=wdata & seq_mask(seq_index);
                            end
                            10'h3ce: begin claimed<=1; gfx_index<=wdata[3:0]; end
                            10'h3cf: begin
                                claimed<=1;
                                if(gfx_index<9) gfx[gfx_index]<=wdata & gfx_mask(gfx_index);
                            end
                            10'h3c0: begin
                                claimed<=1;
                                attribute_data_phase<=!attribute_data_phase;
                                if(!attribute_data_phase) begin
                                    attr_index<=wdata[4:0]; palette_address_source<=wdata[5];
                                end else if(attr_index<20 &&
                                    !(palette_locked && (attr_index<16 || attr_index==17)))
                                    attr[attr_index]<=wdata & attr_mask(attr_index);
                            end
                            10'h3bf: begin claimed<=1; hercules_control<=wdata & 8'h03; end
                            10'h3dd: begin claimed<=1; plantronics_control<=wdata & 8'h70; end
                            10'h3d9: begin claimed<=1; color_select<=wdata & 8'h3f; end
                            default: begin end
                        endcase
                    end
                end
            end
        end
    end
endmodule
