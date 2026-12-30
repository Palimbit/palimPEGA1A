// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// CPU aperture decode and plane selection. Chain odd/even substitutes
// aperture A16 for A0; sequencer odd/even gates the written planes. The
// CGA/MDA/Hercules byte packing is an inferred alias, not a measured layout.
module palim_pega1a_mapper (
    input wire enabled, memory_enable, special, color_address, text_mode, text_page,
    input wire [19:0] cpu_address,
    input wire [1:0] memory_map,
    input wire chain, sequential,
    input wire [3:0] map_mask,
    input wire [2:0] read_select,
    input wire [7:0] hercules_control, plantronics_control,
    output reg claimed,
    output reg [15:0] plane_offset,
    output reg [3:0] write_planes,
    output reg [2:0] read_plane
);
    reg [19:0] origin, limit;
    reg [16:0] offset;
    always @* begin
        case(memory_map)
            0: begin origin=20'ha0000; limit=20'hbffff; end
            1: begin origin=20'ha0000; limit=20'haffff; end
            2: begin origin=20'hb0000; limit=20'hb7fff; end
            3: begin origin=20'hb8000; limit=20'hbffff; end
        endcase
        if(special) begin
            origin=color_address ? 20'hb8000:20'hb0000;
            // CGA+Plantronics 32K; full Hercules 64K only if enabled.
            limit=color_address ? 20'hbffff:
                (hercules_control[1] ? 20'hbffff:20'hb7fff);
        end
        offset=17'(cpu_address-origin);
        // Colorplus swaps the CPU windows, while scanout keeps physical order.
        // Follows the related Paradise PVC4 data sheet; not confirmed on a PEGA1A.
        if(special && color_address && plantronics_control[6] && |plantronics_control[5:4])offset[14]=!offset[14];
        claimed=enabled && memory_enable && cpu_address>=origin && cpu_address<=limit;
        plane_offset=chain ? {offset[16],offset[15:1]}:offset[15:0];
        // Each text page is 64K CPU bytes across the two character/attribute
        // planes (32K per plane). CPU gating is an inferred EGA-compatible alias.
        if(text_mode && chain && !sequential)plane_offset[15]=text_page;
        write_planes=map_mask;
        read_plane=chain ? {read_select[2:1],offset[0]}:read_select;
        if(!sequential) write_planes=map_mask & (offset[0] ? 4'b1010:4'b0101);
        if(special) begin
            plane_offset=offset[16:1];
            if(text_mode)plane_offset[15]=text_page;
            write_planes=offset[0] ? 4'b0010:4'b0001;
            read_plane={2'b00,offset[0]};
        end
    end
endmodule
