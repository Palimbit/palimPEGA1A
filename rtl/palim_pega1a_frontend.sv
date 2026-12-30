// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Register file and planar datapath without the CPU aperture mapper, raster
// or renderer. The caller supplies the plane offset; only sequential
// (non odd/even, non chained) EGA plane access is accepted, other modes are
// answered with an error. Used by the frontend test suite; it is not part of
// palim_pega1a_iga.
module palim_pega1a_frontend (
    input wire clk, reset, enabled,
    input wire io_valid, output wire io_ready, input wire io_write,
    input wire [9:0] io_port, input wire [7:0] io_wdata,
    output wire io_rsp_valid, input wire io_rsp_ready,
    output wire [7:0] io_rdata, output wire io_claimed,
    input wire [3:0] switches_on, input wire irq_pending,
    input wire [7:0] beam_status, input wire [15:0] lightpen_address,
    input wire cpu_valid, output wire cpu_ready, input wire cpu_write,
    input wire [15:0] plane_offset, input wire [7:0] cpu_wdata,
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
    output wire attribute_data_phase, palette_address_source,
    output wire [4:0] attribute_index_probe, output wire [1:0] unlock_probe,
    output wire [31:0] read_latches, output wire planar_mode_ready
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
        .attribute_data_phase(attribute_data_phase),.palette_address_source(palette_address_source),
        .attribute_index_probe(attribute_index_probe),.unlock_probe(unlock_probe)
    );
    // Standard EGA sequential plane access only. Memory Mode bit 2 polarity
    // follows the IBM EGA; the PC1640 Technical Reference is not consistent.
    assign planar_mode_ready=enabled && misc_output[1] && !extended_mode[6] &&
        sequencer_regs[34] && !graphics_regs[49];
    palim_pega1a_planar memory_path (
        .clk(clk),.reset(reset),.valid(cpu_valid),.ready(cpu_ready),.write(cpu_write),
        .address(plane_offset),.wdata(cpu_wdata),.supported_mode(planar_mode_ready),
        .map_mask(sequencer_regs[19:16]),.set_reset(graphics_regs[3:0]),
        .enable_set_reset(graphics_regs[11:8]),.rotate_count(graphics_regs[26:24]),
        .logical_op(graphics_regs[28:27]),.write_mode(graphics_regs[41:40]),
        .read_select(graphics_regs[34:32]),.read_compare(graphics_regs[43]),
        .compare_color(graphics_regs[19:16]),.compare_enable(graphics_regs[59:56]),
        .bit_mask(graphics_regs[71:64]),
        .rsp_valid(cpu_rsp_valid),.rsp_ready(cpu_rsp_ready),.rdata(cpu_rdata),.error(cpu_error),
        .vram_valid(vram_valid),.vram_ready(vram_ready),.vram_write(vram_write),
        .vram_address(vram_address),.vram_wdata(vram_wdata),.vram_be(vram_be),
        .vram_rsp_valid(vram_rsp_valid),.vram_rsp_ready(vram_rsp_ready),
        .vram_rdata(vram_rdata),.vram_error(vram_error),.read_latches(read_latches)
    );
endmodule
