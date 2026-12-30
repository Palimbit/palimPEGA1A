// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// PEGA1A integrated graphics adapter (IGA) of the Amstrad PC1640: registers,
// CPU aperture and planar datapath, raster timing, renderer, font storage and
// the scan port to video memory.
module palim_pega1a_iga #(parameter bit FONT_CACHE=0)(
    input wire clk,reset,enabled,
    input wire io_valid,output wire io_ready,input wire io_write,
    input wire [9:0] io_port,input wire [7:0] io_wdata,
    output wire io_rsp_valid,input wire io_rsp_ready,output wire [7:0] io_rdata,output wire io_claimed,
    input wire [3:0] switches_on,input wire lightpen,lightpen_button_n,
    input wire cpu_valid,output wire cpu_ready,input wire cpu_write,
    input wire [19:0] cpu_address,input wire [7:0] cpu_wdata,
    output wire cpu_rsp_valid,input wire cpu_rsp_ready,output wire [7:0] cpu_rdata,output wire cpu_error,
    output wire vram_valid,input wire vram_ready,output wire vram_write,
    output wire [15:0] vram_address,output wire [31:0] vram_wdata,output wire [3:0] vram_be,
    input wire vram_rsp_valid,output wire vram_rsp_ready,input wire [31:0] vram_rdata,
    output wire scan_valid,input wire scan_ready,output wire [15:0] scan_address,
    input wire scan_rsp_valid,output wire scan_rsp_ready,input wire [31:0] scan_rdata,
    output reg pixel_ce,hsync_n,vsync_n,active,
    output reg [11:0] x,y,output wire [11:0] htotal,vtotal,hdisplay,vdisplay,
    output wire [5:0] red,green,blue,output wire [3:0] pixel_color,
    output wire line_tick,frame_tick,irq_pending,underflow,output wire [31:0] missed_pixels,
    output wire [7:0] beam_status,output wire [15:0] pen_address,
    output wire [39:0] sequencer_regs,output wire [71:0] graphics_regs,
    output wire [159:0] attribute_regs,output wire [199:0] crtc_regs,
    output wire [7:0] misc_output,extended_mode,color_mode,mono_mode,
    output wire [7:0] glyph_character,glyph_bits,output wire [4:0] glyph_row
);
    wire [7:0] hercules_control,plantronics_control,color_select;
    wire palette_source,legacy_graphics;wire [4:0] cell_width;
    wire [5:0] blink;wire [1:0] unlock_probe;
    wire font_valid,font_reply,font_plane;wire [15:0] font_address,font_data;
    wire device_vram_valid,device_vram_ready,cache_write_ready;
    assign vram_valid=device_vram_valid && (!vram_write || cache_write_ready);
    assign device_vram_ready=vram_ready && (!vram_write || cache_write_ready);
    wire renderer_scan_valid,renderer_scan_ready,renderer_scan_reply;
    wire [15:0] renderer_scan_address;
    wire renderer_scan_rsp_ready;
    generate if(FONT_CACHE)begin:cached_fonts
    wire font_mem_valid,font_mem_ready;wire [15:0] font_mem_address;
    reg font_owner;
    always @(posedge clk)begin
        if(reset)font_owner<=0;
        else if(scan_valid && scan_ready)font_owner<=font_mem_valid;
    end
    assign scan_valid=font_mem_valid || renderer_scan_valid;
    assign scan_address=font_mem_valid ? font_mem_address:renderer_scan_address;
    assign font_mem_ready=scan_ready && font_mem_valid;
    assign renderer_scan_ready=scan_ready && !font_mem_valid;
    assign renderer_scan_reply=scan_rsp_valid && !font_owner;
    assign scan_rsp_ready=renderer_scan_rsp_ready;
    palim_pega1a_font_cache fonts(.clk(clk),.reset(reset),
        .write_valid(vram_valid && vram_ready && vram_write),.write_address(vram_address),
        .write_ready(cache_write_ready),
        .write_data(vram_wdata),.write_planes(vram_be),
        .read_valid(font_valid),.read_address(font_address),.read_planes(font_plane ? 2'b10:2'b01),.read_rsp_valid(font_reply),.read_data(font_data),
        .mem_valid(font_mem_valid),.mem_ready(font_mem_ready),.mem_address(font_mem_address),
        .mem_rsp_valid(scan_rsp_valid && font_owner),.mem_rdata(scan_rdata));
    end else begin:shadow_fonts
    assign cache_write_ready=1'b1;
    assign scan_valid=renderer_scan_valid;assign scan_address=renderer_scan_address;
    assign renderer_scan_ready=scan_ready;assign renderer_scan_reply=scan_rsp_valid;
    assign scan_rsp_ready=renderer_scan_rsp_ready;
    palim_pega1a_font_shadow fonts(.clk(clk),.reset(reset),
        .write_valid(vram_valid && vram_ready && vram_write),.write_address(vram_address),
        .write_data(vram_wdata),.write_planes(vram_be),
        .read_valid(font_valid),.read_address(font_address),.read_rsp_valid(font_reply),.read_data(font_data));
    end endgenerate
    wire [7:0] beam_base;wire [15:0] current_ma;
    wire raw_ce,raw_hs,raw_vs,raw_active,raw_blank;wire [11:0] raw_x,raw_y;
    reg stage_ce,stage_hs,stage_vs,stage_active;reg [11:0] stage_x,stage_y;
    always @(posedge clk)begin
        stage_ce<=raw_ce;stage_hs<=raw_hs;stage_vs<=raw_vs;stage_active<=raw_active;stage_x<=raw_x;stage_y<=raw_y;
        pixel_ce<=stage_ce;hsync_n<=stage_hs;vsync_n<=stage_vs;active<=stage_active;x<=stage_x;y<=stage_y;
    end
    wire r_primary=red>=42,g_primary=green>=42,b_primary=blue>=42;
    wire r_secondary=red==21 || red==63,g_secondary=green==21 || green==63,b_secondary=blue==21 || blue==63;
    reg [1:0] diagnostic;
    always @* begin
        case(attribute_regs[149:148])
            0:diagnostic={r_primary,b_primary};
            1:diagnostic={r_secondary,g_secondary};
            2:diagnostic={b_secondary,g_primary};
            default:diagnostic=0; // Unspecified mux selection.
        endcase
    end
    assign beam_status={beam_base[7:6],diagnostic,
        (extended_mode[6] && !misc_output[0] ? !(|red || |green || |blue):beam_base[3]),beam_base[2:0]};
    palim_pega1a_device iga(.clk(clk),.reset(reset),.enabled(enabled),
        .io_valid(io_valid),.io_ready(io_ready),.io_write(io_write),.io_port(io_port),.io_wdata(io_wdata),
        .io_rsp_valid(io_rsp_valid),.io_rsp_ready(io_rsp_ready),.io_rdata(io_rdata),.io_claimed(io_claimed),
        .switches_on(switches_on),.irq_pending(irq_pending),.beam_status(beam_status),.lightpen_address(pen_address),
        .cpu_valid(cpu_valid),.cpu_ready(cpu_ready),.cpu_write(cpu_write),
        .cpu_address(cpu_address),.cpu_wdata(cpu_wdata),
        .cpu_rsp_valid(cpu_rsp_valid),.cpu_rsp_ready(cpu_rsp_ready),.cpu_rdata(cpu_rdata),.cpu_error(cpu_error),
        .vram_valid(device_vram_valid),.vram_ready(device_vram_ready),.vram_write(vram_write),.vram_address(vram_address),.vram_wdata(vram_wdata),.vram_be(vram_be),
        .vram_rsp_valid(vram_rsp_valid),.vram_rsp_ready(vram_rsp_ready),.vram_rdata(vram_rdata),.vram_error(1'b0),
        .sequencer_regs(sequencer_regs),.graphics_regs(graphics_regs),.attribute_regs(attribute_regs),.crtc_regs(crtc_regs),
        .misc_output(misc_output),.extended_mode(extended_mode),.hercules_control(hercules_control),.plantronics_control(plantronics_control),
        .color_mode(color_mode),.mono_mode(mono_mode),.color_select(color_select),.palette_address_source(palette_source),.unlock_probe(unlock_probe));
    palim_pega1a_timing timing(.clk(clk),.reset(reset),.enabled(enabled),
        .seq(sequencer_regs),.crtc(crtc_regs),.misc(misc_output),.ext(extended_mode),.color_mode(color_mode),.mono_mode(mono_mode),.hercules(hercules_control),
        .lightpen(lightpen),.lightpen_button_n(lightpen_button_n),.beam_address(current_ma),
        .io_accept(io_valid && io_ready),.io_write(io_write),.io_port(io_port),.unlock_count(unlock_probe),
        .pixel_ce(raw_ce),.x(raw_x),.y(raw_y),.line_tick(line_tick),.frame_tick(frame_tick),
        .active(raw_active),.blank(raw_blank),.hsync_n(raw_hs),.vsync_n(raw_vs),.status(beam_base),.irq_pending(irq_pending),.pen_address(pen_address),
        .htotal(htotal),.vtotal(vtotal),.hdisplay(hdisplay),.vdisplay(vdisplay),.cell_width(cell_width),.legacy_graphics(legacy_graphics),.blink_counter(blink));
    palim_pega1a_renderer renderer(.clk(clk),.reset(reset),.pixel_ce(raw_ce),.line_tick(line_tick),.active(raw_active),.blank(raw_blank),
        .x(raw_x),.y(raw_y),.vtotal(vtotal),.hdisplay(hdisplay),.cell_width(cell_width),.legacy_graphics(legacy_graphics),.palette_source(palette_source),
        .blink(blink),.seq(sequencer_regs),.gfx(graphics_regs),.attr(attribute_regs),.crtc(crtc_regs),.misc(misc_output),.ext(extended_mode),
        .hercules(hercules_control),.plantronics(plantronics_control),.color_mode(color_mode),.mono_mode(mono_mode),.color_select(color_select),
        .scan_valid(renderer_scan_valid),.scan_ready(renderer_scan_ready),.scan_address(renderer_scan_address),.scan_rsp_valid(renderer_scan_reply),
        .scan_rsp_ready(renderer_scan_rsp_ready),.scan_rdata(scan_rdata),.red(red),.green(green),.blue(blue),.pixel_color(pixel_color),
        .font_valid(font_valid),.font_read_address(font_address),.font_plane(font_plane),.font_rsp_valid(font_reply),.font_rdata(font_data),
        .underflow(underflow),.missed_pixels(missed_pixels),.glyph_character(glyph_character),.glyph_bits(glyph_bits),.glyph_row(glyph_row),.beam_address(current_ma));
endmodule
