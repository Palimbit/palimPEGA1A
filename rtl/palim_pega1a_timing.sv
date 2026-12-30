// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Programmable EGA/6845 raster timing, light pen latch and vertical
// interrupt. pixel_ce comes from a phase accumulator that produces the
// 14.31818 or 16.257 MHz dot rate from the 48 MHz clock; it is not a model
// of the original clock circuit.
module palim_pega1a_timing (
    input wire clk,reset,enabled,
    input wire [39:0] seq,
    input wire [199:0] crtc,
    input wire [7:0] misc,ext,color_mode,mono_mode,hercules,
    input wire lightpen,lightpen_button_n,input wire [15:0] beam_address,
    input wire io_accept,io_write,input wire [9:0] io_port,
    input wire [1:0] unlock_count,
    output reg pixel_ce,output reg [11:0] x,y,
    output reg line_tick,frame_tick,
    output wire active,blank,hsync_n,vsync_n,
    output wire [7:0] status,
    output reg irq_pending,output reg [15:0] pen_address,
    output reg [11:0] htotal,vtotal,hdisplay,vdisplay,
    output wire [4:0] cell_width,
    output wire legacy_graphics,
    output reg [5:0] blink_counter
);
    wire special=ext[6],color_bank=misc[0];
    assign legacy_graphics=color_bank ? color_mode[1]:(mono_mode[1] && hercules[0]);
    wire double_dot=special ? (color_bank && (!color_mode[0] || legacy_graphics)):seq[11];
    assign cell_width=special ? (color_bank ? (double_dot ? 5'd16:5'd8):
        (legacy_graphics ? 5'd16:5'd9)):(seq[8] ? (double_dot ? 5'd16:5'd8):(double_dot ? 5'd18:5'd9));
    wire [8:0] ht_chars={1'b0,crtc[7:0]}+(special ? 9'd1:9'd2);
    wire [11:0] next_htotal=12'(ht_chars*cell_width);
    wire [11:0] next_hdisplay=12'(({1'b0,crtc[15:8]}+(special ? 9'd0:9'd1))*cell_width);
    wire [8:0] ega_vtotal={crtc[56],crtc[55:48]};
    wire [8:0] ega_vdisplay={crtc[57],crtc[151:144]};
    wire [5:0] row_height={1'b0,crtc[76:72]}+6'd1;
    wire [11:0] next_vtotal=special ? 12'(({1'b0,crtc[39:32]}+9'd1)*row_height+{7'b0,crtc[44:40]}):
        {3'b0,ega_vtotal}+12'd2;
    wire [11:0] next_vdisplay=special ? 12'(crtc[55:48]*row_height):{3'b0,ega_vdisplay}+12'd1;
    wire [11:0] hs_start=12'(crtc[39:32]*cell_width);
    wire [11:0] hs_width=12'(({1'b0,crtc[44:40]}-{1'b0,crtc[36:32]}) & 6'd31)*cell_width;
    wire [11:0] legacy_hs_start=12'(crtc[23:16]*cell_width);
    wire [4:0] legacy_hs_chars=crtc[27:24]==0 ? 5'd16:{1'b0,crtc[27:24]};
    wire hs=special ? (x>=legacy_hs_start && x<legacy_hs_start+12'(legacy_hs_chars*cell_width)):
        (x>=hs_start && x<hs_start+hs_width);
    wire [11:0] vs_start=special ? 12'(crtc[63:56]*row_height):{3'b0,crtc[58],crtc[135:128]};
    wire [4:0] vs_width=special ? 5'd16:
        ((crtc[139:136]-crtc[131:128])==0 ? 5'd16:{1'b0,(crtc[139:136]-crtc[131:128])});
    wire vs=y>=vs_start && y<vs_start+{7'b0,vs_width};
    assign hsync_n=!hs;assign vsync_n=!vs;
    wire display_enable=special ? (color_bank ? (color_mode[3] || ext[2]):mono_mode[3]):1'b1;
    wire [12:0] hc_full;wire [8:0] hc=hc_full[8:0];
    palim_pega1a_cells horizontal_cell(.position({1'b0,x}),.width(cell_width),.column(hc_full),.dot());
    wire [8:0] hb_start={1'b0,crtc[23:16]};
    wire [8:0] hb_end0={hb_start[8:5],crtc[28:24]};
    wire [9:0] hb_end=hb_end0<=hb_start ? {1'b0,hb_end0}+10'd32:{1'b0,hb_end0};
    wire hb=hb_end>={1'b0,ht_chars} ? (hc>=hb_start || hc<{4'b0,crtc[28:24]}):
        (hc>=hb_start && {1'b0,hc}<hb_end);
    wire [8:0] vb_start={crtc[59],crtc[175:168]};
    wire [8:0] vb_end0={vb_start[8:5],crtc[180:176]};
    wire [9:0] vb_end=vb_end0<=vb_start ? {1'b0,vb_end0}+10'd32:{1'b0,vb_end0};
    wire vb={2'b0,vb_end}>=vtotal ? (y>={3'b0,vb_start} || y<{7'b0,crtc[180:176]}):
        (y>={3'b0,vb_start} && y<{2'b0,vb_end});
    assign blank=!enabled || (special ? (hs || vs):(hb || vb));
    assign active=enabled && display_enable && !blank && x<hdisplay && y<vdisplay;
    reg pen_latched,last_pen,last_vs;
    // TR1.11.3 explicitly specifies inverted VSYNC at bit3; do not substitute
    // VGA status polarity. IGA composition supplies mono video and diagnostic mux.
    assign status={(!special || color_bank || !vs),!special,2'b00,!vs,lightpen_button_n,pen_latched,(x>=hdisplay || y>=vdisplay)};
    reg [25:0] dot_phase;
    wire [26:0] dot_sum={1'b0,dot_phase}+(misc[3:2]==1 ? 27'd16257000:27'd14318180);
    wire dot=dot_sum>=27'd48000000;
    wire selected_bank=io_port[9:4]==(color_bank ? 6'h3d:6'h3b);
    wire pen_clear=io_accept && io_write && selected_bank && io_port[3:0]==4'hb && unlock_count!=2;
    wire pen_strobe=io_accept && io_write && selected_bank && io_port[3:0]==4'hc;
    always @(posedge clk) begin
        if(reset) begin
            htotal<=0;hdisplay<=0;vtotal<=0;vdisplay<=0;
            dot_phase<=0;pixel_ce<=0;x<=0;y<=0;line_tick<=0;frame_tick<=0;
            irq_pending<=0;pen_address<=0;pen_latched<=0;last_pen<=0;last_vs<=0;blink_counter<=0;
        end else begin
            htotal<=next_htotal;hdisplay<=next_hdisplay;vtotal<=next_vtotal;vdisplay<=next_vdisplay;
            dot_phase<=26'(dot ? dot_sum-27'd48000000:dot_sum);
            pixel_ce<=dot;line_tick<=0;frame_tick<=0;
            if(dot && htotal>0 && vtotal>0) begin
                if(x+12'd1>=htotal) begin
                    x<=0;line_tick<=1;
                    if(y+12'd1>=vtotal) begin y<=0;frame_tick<=1;blink_counter<=blink_counter+1'b1;end
                    else y<=y+1'b1;
                end else x<=x+1'b1;
            end
            last_vs<=vs;last_pen<=lightpen;
            if(!crtc[140]) irq_pending<=0;
            else if(!last_vs && vs && !crtc[141] && !special) irq_pending<=1;
            if(pen_clear) pen_latched<=0;
            else if((lightpen && !last_pen) || pen_strobe) begin pen_address<=beam_address;pen_latched<=1;end
        end
    end
endmodule
