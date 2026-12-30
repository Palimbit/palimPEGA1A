// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// IGA register and CPU memory path: register file, CPU aperture mapper and
// planar datapath. A memory access outside the selected aperture is answered
// with FFh (open bus) and does not reach video memory.
module palim_pega1a_device (
    input wire clk, reset, enabled,
    input wire io_valid, output wire io_ready, input wire io_write,
    input wire [9:0] io_port, input wire [7:0] io_wdata,
    output wire io_rsp_valid, input wire io_rsp_ready,
    output wire [7:0] io_rdata, output wire io_claimed,
    input wire [3:0] switches_on, input wire irq_pending,
    input wire [7:0] beam_status, input wire [15:0] lightpen_address,
    input wire cpu_valid, output wire cpu_ready, input wire cpu_write,
    input wire [19:0] cpu_address, input wire [7:0] cpu_wdata,
    output wire cpu_rsp_valid, input wire cpu_rsp_ready,
    output wire [7:0] cpu_rdata, output wire cpu_error,
    output wire vram_valid, input wire vram_ready,
    output wire vram_write, output wire [15:0] vram_address,
    output wire [31:0] vram_wdata, output wire [3:0] vram_be,
    input wire vram_rsp_valid, output wire vram_rsp_ready,
    input wire [31:0] vram_rdata, input wire vram_error,
    output wire [39:0] sequencer_regs, output wire [71:0] graphics_regs,
    output wire [159:0] attribute_regs, output wire [199:0] crtc_regs,
    output wire [7:0] misc_output, extended_mode, hercules_control,
    output wire [7:0] plantronics_control, color_mode, mono_mode, color_select,
    output wire [1:0] unlock_probe,output wire palette_address_source
);
    palim_pega1a_registers regs (
        .clk(clk),.reset(reset),.enabled(enabled),
        .valid(io_valid),.ready(io_ready),.write(io_write),.port(io_port),.wdata(io_wdata),
        .rsp_valid(io_rsp_valid),.rsp_ready(io_rsp_ready),.rdata(io_rdata),.claimed(io_claimed),
        .switches_on(switches_on),.irq_pending(irq_pending),.beam_status(beam_status),
        .lightpen_address(lightpen_address),.misc_output(misc_output),.extended_mode(extended_mode),
        .hercules_control(hercules_control),.plantronics_control(plantronics_control),
        .color_mode(color_mode),.mono_mode(mono_mode),.color_select(color_select),
        .sequencer_regs(sequencer_regs),.graphics_regs(graphics_regs),
        .attribute_regs(attribute_regs),.crtc_regs(crtc_regs),
        .attribute_data_phase(),.palette_address_source(palette_address_source),
        .attribute_index_probe(),.unlock_probe(unlock_probe)
    );
    wire claimed;
    wire [15:0] address;
    wire [3:0] planes;
    wire [2:0] select_plane;
    palim_pega1a_mapper mapper(.enabled(enabled),.memory_enable(misc_output[1]),
        .text_page(misc_output[5]),.text_mode(extended_mode[6] ? (misc_output[0] ? !color_mode[1]:!(mono_mode[1] && hercules_control[0])):!attribute_regs[128]),
        .special(extended_mode[6]),.color_address(misc_output[0]),.cpu_address(cpu_address),
        .memory_map(graphics_regs[51:50]),.chain(graphics_regs[49]),
        .sequential(sequencer_regs[34]),.map_mask(sequencer_regs[19:16]),
        .read_select(graphics_regs[34:32]),.hercules_control(hercules_control),.plantronics_control(plantronics_control),
        .claimed(claimed),.plane_offset(address),.write_planes(planes),.read_plane(select_plane));
    reg open_reply;
    wire p_ready,p_reply,p_error;
    wire [7:0] p_data;
    assign cpu_ready=!open_reply && p_ready && !reset;
    assign cpu_rsp_valid=open_reply || p_reply;
    assign cpu_rdata=open_reply ? 8'hff:p_data;
    assign cpu_error=!open_reply && p_error;
    always @(posedge clk) begin
        if(reset) open_reply<=0;
        else begin
            if(open_reply && cpu_rsp_ready) open_reply<=0;
            if(cpu_valid && cpu_ready && !claimed) open_reply<=1;
        end
    end
    wire special=extended_mode[6];
    palim_pega1a_planar path(
        .clk(clk),.reset(reset),.valid(cpu_valid && !open_reply && claimed),.ready(p_ready),
        .write(cpu_write),.address(address),.wdata(cpu_wdata),.supported_mode(1'b1),
        .map_mask(planes),.set_reset(special ? 4'b0:graphics_regs[3:0]),
        .enable_set_reset(special ? 4'b0:graphics_regs[11:8]),
        .rotate_count(special ? 3'b0:graphics_regs[26:24]),
        .logical_op(special ? 2'b0:graphics_regs[28:27]),
        .write_mode(special ? 2'b0:graphics_regs[41:40]),.read_select(select_plane),
        .read_compare(!special && graphics_regs[43]),.compare_color(graphics_regs[19:16]),
        .compare_enable(graphics_regs[59:56]),.bit_mask(special ? 8'hff:graphics_regs[71:64]),
        .rsp_valid(p_reply),.rsp_ready(cpu_rsp_ready && !open_reply),.rdata(p_data),.error(p_error),
        .vram_valid(vram_valid),.vram_ready(vram_ready),.vram_write(vram_write),
        .vram_address(vram_address),.vram_wdata(vram_wdata),.vram_be(vram_be),
        .vram_rsp_valid(vram_rsp_valid),.vram_rsp_ready(vram_rsp_ready),
        .vram_rdata(vram_rdata),.vram_error(vram_error),.read_latches());
endmodule
