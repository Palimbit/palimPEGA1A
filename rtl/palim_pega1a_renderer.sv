// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
// Renderer: fetches the next scan line into one of two tagged line buffers
// while the current one is displayed, independently of the CPU read latches,
// and turns it into colour indices and RGB. A cell that was not fetched in
// time is counted and shown as black; the beam never stops.
// Video memory aliasing, prefetch visibility and clock phase are assumptions
// that have not been compared with an original PEGA1A.
module palim_pega1a_renderer (
    input wire clk,reset,pixel_ce,line_tick,active,blank,
    input wire [11:0] x,y,vtotal,hdisplay,
    input wire [4:0] cell_width,
    input wire legacy_graphics,palette_source,
    input wire [5:0] blink,
    input wire [39:0] seq,input wire [71:0] gfx,
    input wire [159:0] attr,input wire [199:0] crtc,
    input wire [7:0] misc,ext,hercules,plantronics,color_mode,mono_mode,color_select,
    output wire scan_valid,input wire scan_ready,output reg [15:0] scan_address,
    input wire scan_rsp_valid,output wire scan_rsp_ready,input wire [31:0] scan_rdata,
    output wire font_valid,output wire [15:0] font_read_address,output wire font_plane,
    input wire font_rsp_valid,input wire [15:0] font_rdata,
    output reg [5:0] red,green,blue,output reg [3:0] pixel_color,
    output reg underflow,output reg [31:0] missed_pixels,
    output reg [7:0] glyph_character,glyph_bits,output reg [4:0] glyph_row,
    output wire [15:0] beam_address
);
    reg [31:0] line0[0:255],line1[0:255];
    reg [11:0] tag0,tag1,target_y;
    reg [8:0] filled0,filled1,fetch_column,fetch_count;
    reg [3:0] state;
    localparam [3:0] IDLE=0,MAIN_REQ=1,MAIN_WAIT=2,EXTRA_REQ=3,EXTRA_WAIT=4,STORE=5,DIVIDE=6,PRODUCT=7,ADDRESS=8,FONT_REQ=9,FONT_WAIT=10;
    reg [11:0] dividend,quotient;reg [6:0] remainder;reg [5:0] divisor;reg [3:0] steps;
    reg [15:0] row_start,row_product,row_ma0,row_ma1;reg [8:0] row_stride;reg selected_page;
    wire [6:0] shifted_remainder={remainder[5:0],dividend[11]};
    wire subtract=shifted_remainder>={1'b0,divisor};
    reg [31:0] main_word,extra_word;
    reg [15:0] fetch_ma,font_address;
    reg [4:0] fetch_ra;
    reg fetch_text,fetch_special,fetch_plan;
    reg [1:0] fetch_font_plane;
    wire special=ext[6];
    wire text_blink_enabled=special ? (misc[0] ? color_mode[5]:mono_mode[5]):attr[131];
    wire text_mode=special ? !legacy_graphics:!attr[128];
    wire [5:0] row_height={1'b0,crtc[76:72]}+6'd1;
    wire [15:0] start_address={crtc[103:96],crtc[111:104]};
    wire [11:0] next_y=y+12'd1>=vtotal ? 12'd0:y+12'd1;
    // TR1.11 register 13h: text with nine dots per cell shifts in the order
    // 8, 0..7, so 8 is no shift and 0 is one dot. All other modes: 0..7.
    // Values 9 to 15 are not defined; here they do not shift nine-dot text.
    wire nine_dots=text_mode && !seq[8];
    wire [3:0] panning=special ? 4'd0:!nine_dots ? attr[155:152]:attr[155] ? 4'd0:{1'b0,attr[154:152]}+4'd1;
    wire [12:0] display_columns;
    palim_pega1a_cells count_cells(.position({1'b0,hdisplay}),.width(cell_width),.column(display_columns),.dot());
    wire [8:0] columns=display_columns[8:0]+(|panning ? 9'd1:9'd0);
    // TR1.11.3: line compare is CRTC18h, with bit8 in Overflow bit4.
    wire [8:0] split_line={crtc[60],crtc[199:192]};
    wire split=!special && next_y>{3'b0,split_line};
    wire [11:0] source_y=split ? next_y-{3'b0,split_line}-12'd1:next_y+{7'b0,crtc[68:64]};
    wire [1:0] map_a=seq[27:26],map_b=seq[25:24];
    assign scan_valid=(state==MAIN_REQ || state==EXTRA_REQ) && !reset;
    // Reset does not reset the external memory controller. A scan reply still
    // outstanding at reset is accepted and dropped; with one outstanding
    // command per client it cannot be confused with a new request.
    assign scan_rsp_ready=!reset;
    assign font_valid=state==FONT_REQ && !reset;
    assign font_read_address=font_address;
    assign font_plane=fetch_font_plane[0];
    reg [15:0] legacy_word;
    always @* begin
        legacy_word=fetch_ma+{7'b0,fetch_column};
        if(fetch_special && !fetch_text) begin
            if(misc[0]) legacy_word=legacy_word+{3'b0,fetch_ra[0],12'b0};
            else legacy_word=legacy_word+{1'b0,(mono_mode[7] && hercules[1]),fetch_ra[1:0],12'b0};
        end
        // CRTC17 selects RA0 at CPU address13. Odd/even word layout
        // uses plane address12; byte layout (BIOS mode6) uses address13.
        if(!fetch_special && !fetch_text && !crtc[184]) begin
            if(crtc[190])legacy_word[13]=fetch_ra[0];
            else legacy_word[12]=fetch_ra[0];
        end
        scan_address=legacy_word;
        if(state==EXTRA_REQ || state==EXTRA_WAIT)
            scan_address=fetch_text ? font_address:(legacy_word ^ 16'h2000);
    end
    wire [31:0] packed_text={fetch_ra,3'b0,extra_word[fetch_font_plane*8 +:8],main_word[15:0]};
    always @(posedge clk) begin
        if(reset) begin
            state<=IDLE;tag0<=12'hfff;tag1<=12'hfff;filled0<=0;filled1<=0;
            target_y<=0;fetch_column<=0;fetch_count<=0;main_word<=0;extra_word<=0;
            fetch_ma<=0;fetch_ra<=0;fetch_text<=0;fetch_special<=0;fetch_plan<=0;
            fetch_font_plane<=2;font_address<=0;
            dividend<=0;quotient<=0;remainder<=0;divisor<=1;steps<=0;row_start<=0;row_product<=0;row_stride<=0;selected_page<=0;row_ma0<=0;row_ma1<=0;
        end else begin
            case(state)
                IDLE: if(line_tick && next_y<12'd512 && columns!=0) begin
                    target_y<=next_y;fetch_column<=0;fetch_count<=columns[8] ? 9'd256:columns; // one line buffer
                    fetch_text<=text_mode;fetch_special<=special;fetch_plan<=special && misc[0] && |plantronics[5:4];
                    dividend<=source_y;quotient<=0;remainder<=0;divisor<=row_height;steps<=12;
                    row_start<=split ? 16'd0:start_address;row_stride<=special ? {1'b0,crtc[15:8]}:({1'b0,crtc[159:152]}<<1);
                    selected_page<=misc[5];state<=DIVIDE;
                    if(next_y[0])begin tag1<=next_y;filled1<=0;end
                    else begin tag0<=next_y;filled0<=0;end
                end
                DIVIDE:begin
                    dividend<={dividend[10:0],1'b0};quotient<={quotient[10:0],subtract};
                    remainder<=subtract ? shifted_remainder-{1'b0,divisor}:shifted_remainder;
                    steps<=steps-1'b1;if(steps==1)state<=PRODUCT;
                end
                PRODUCT:begin row_product<=16'(quotient*row_stride);state<=ADDRESS;end
                ADDRESS:begin
                    fetch_ma<=fetch_text ? ((row_start+row_product) | {selected_page,15'b0}):(row_start+row_product);
                    fetch_ra<=remainder[4:0];
                    if(target_y[0])row_ma1<=row_start+row_product;else row_ma0<=row_start+row_product;
                    state<=MAIN_REQ;
                end
                MAIN_REQ:if(scan_ready)state<=MAIN_WAIT;
                MAIN_WAIT:if(scan_rsp_valid)begin
                    main_word<=scan_rdata;
                    if(fetch_text) begin
                        font_address<={((scan_rdata[11]) ? map_a:map_b),14'b0}+
                            {3'b0,scan_rdata[7:0],5'b0}+{11'b0,fetch_ra};
                        fetch_font_plane<=ext[3] ? 2'd3:2'd2;
                        state<=FONT_REQ;
                    end else if(fetch_plan)state<=EXTRA_REQ;
                    else begin extra_word<=0;state<=STORE;end
                end
                EXTRA_REQ:if(scan_ready)state<=EXTRA_WAIT;
                EXTRA_WAIT:if(scan_rsp_valid)begin extra_word<=scan_rdata;state<=STORE;end
                FONT_REQ:state<=FONT_WAIT;
                FONT_WAIT:if(font_rsp_valid)begin extra_word<={font_rdata,16'b0};state<=STORE;end
                STORE:begin
                    if(target_y[0])begin line1[fetch_column[7:0]]<=fetch_text ? packed_text:(!fetch_special ? main_word:{extra_word[15:0],main_word[15:0]});filled1<=fetch_column+1'b1;end
                    else begin line0[fetch_column[7:0]]<=fetch_text ? packed_text:(!fetch_special ? main_word:{extra_word[15:0],main_word[15:0]});filled0<=fetch_column+1'b1;end
                    if(fetch_column+1'b1>=fetch_count)state<=IDLE;
                    else begin fetch_column<=fetch_column+1'b1;state<=MAIN_REQ;end
                end
                default:state<=IDLE;
            endcase
        end
    end
    reg [31:0] pixel_word;
    reg [31:0] read0,read1;
    reg [11:0] draw_y;
    reg draw_active,draw_ce,draw_blank;
    wire [12:0] scan_x={1'b0,x}+{9'b0,panning};
    wire [12:0] read_cell;wire [4:0] read_dot;reg [8:0] draw_cell;reg [4:0] draw_dot;
    wire [7:0] read_column=read_cell[7:0];
    palim_pega1a_cells read_position(.position(scan_x),.width(cell_width),.column(read_cell),.dot(read_dot));
    // Synchronous read permits two 256x32 embedded RAMs, no VRAM duplication.
    always @(posedge clk)begin
        read0<=line0[read_column];read1<=line1[read_column];
        draw_y<=y;draw_cell<=read_cell[8:0];draw_dot<=read_dot;draw_active<=active;draw_ce<=pixel_ce;draw_blank<=blank;
    end
    reg [8:0] column;
    reg [4:0] dot;
    reg present,ink,cursor,blink_hidden;
    reg [7:0] glyph,attribute_byte,character_byte;
    reg [3:0] index_color;
    reg [5:0] ega_rgb;
    reg [15:0] primary_bits,secondary_bits;
    reg [1:0] pair0,pair1;
    reg [4:0] logical_dot;
    reg [15:0] display_ma;
    // EGA Cursor End bits6:5 delay the cursor by character clocks. The
    // MC6845-compatible register does not use these bits for this purpose.
    wire [15:0] cursor_address={crtc[119:112],crtc[127:120]}+
        (special ? 16'd0:{14'b0,crtc[94:93]});
    function automatic [5:0] component(input bit primary,input bit secondary);
        component=(primary ? 6'd42:6'd0)+(secondary ? 6'd21:6'd0);
    endfunction
    always @* begin
        column=draw_cell;dot=draw_dot;
        pixel_word=draw_y[0] ? read1:read0;
        present=draw_y[0] ? tag1==draw_y && column<filled1:tag0==draw_y && column<filled0;
        attribute_byte=pixel_word[15:8];character_byte=pixel_word[7:0];glyph=pixel_word[23:16];
        glyph_character=character_byte;glyph_bits=glyph;glyph_row=pixel_word[31:27];
        logical_dot=dot;
        if(!special && seq[11])logical_dot=dot>>1;
        if(special && misc[0] && !legacy_graphics && !color_mode[0])logical_dot=dot>>1;
        ink=logical_dot<8 ? glyph[7-logical_dot[2:0]]:
            (logical_dot==8 && attr[130] && character_byte>=8'hc0 && character_byte<=8'hdf && glyph[0]);
        display_ma=(draw_y[0] ? row_ma1:row_ma0)+{7'b0,column};
        cursor=display_ma==cursor_address &&
            (pixel_word[31:27]>=crtc[84:80] && (pixel_word[31:27]<=crtc[92:88] || (!special && crtc[92:88]==0 && crtc[84:80]!=0))) && !crtc[85] && !blink[3];
        blink_hidden=attribute_byte[7] && text_blink_enabled && blink[4];
        index_color=attr[139:136];primary_bits={pixel_word[7:0],pixel_word[15:8]};secondary_bits={pixel_word[23:16],pixel_word[31:24]};pair0=0;pair1=0;
        if(text_mode)begin
            if(cursor || (ink && !blink_hidden))begin
                index_color=attribute_byte[3:0];
                if(!special && map_a!=map_b)index_color[3]=0;
            end else index_color={(text_blink_enabled ? 1'b0:attribute_byte[7]),attribute_byte[6:4]};
            if((special && !misc[0]) || (!special && attr[129])) begin
                // MDA visibility/reverse/underline rules, color = monochrome white.
                if((attribute_byte & 8'h77)==0)index_color=0;
                // TR1.11.1.2: bit7 selects inverse background intensity or
                // character blink. Bit3 does not intensify inverse foreground.
                else if((attribute_byte & 8'h77)==8'h70)
                    index_color=(cursor || (ink && !blink_hidden)) ? 0:{(!text_blink_enabled && attribute_byte[7]),3'b111};
                else index_color=(ink || cursor || ((attribute_byte & 8'h77)==1 && {7'b0,pixel_word[31:27]}==(special ? 12'd13:12'(crtc[167:160]&8'h1f)))) && !blink_hidden ? {attribute_byte[3],3'b111}:0;
            end
        end else if(!special) begin
            for(integer n=0;n<4;n=n+1) index_color[n]=pixel_word[n*8+7-logical_dot[2:0]] && attr[144+n];
            if(gfx[45])begin
                // EGA packed serializer: even/odd bits, first plane then next.
                index_color[0]=pixel_word[(logical_dot[2] ? 8:0)+6-2*logical_dot[1:0]];
                index_color[1]=pixel_word[(logical_dot[2] ? 8:0)+7-2*logical_dot[1:0]];
                index_color[2]=pixel_word[(logical_dot[2] ? 24:16)+6-2*logical_dot[1:0]];
                index_color[3]=pixel_word[(logical_dot[2] ? 24:16)+7-2*logical_dot[1:0]];
                index_color=index_color & attr[147:144];
            end
            if(attr[131] && blink[4])index_color[3]=!index_color[3];
        end else if(!misc[0]) index_color=primary_bits[15-dot[3:0]] ? 4'hf:0;
        else begin
            if(plantronics[4])begin
                pair0=2'(primary_bits>>(14-2*(dot>>1)));pair1=2'(secondary_bits>>(14-2*(dot>>1)));index_color={pair1,pair0};
            end else if(plantronics[5])begin
                pair0={secondary_bits[15-dot[3:0]],primary_bits[15-dot[3:0]]};
                case(pair0)
                    0:index_color=0;
                    1:index_color={color_select[4],2'b01,(color_select[5] || color_mode[2])};
                    2:index_color={color_select[4],2'b10,(color_select[5] && !color_mode[2])};
                    3:index_color={color_select[4],2'b11,(color_select[5] || color_mode[2])};
                endcase
            end else if(color_mode[4])index_color=primary_bits[15-dot[3:0]] ? color_select[3:0]:0;
            else begin
                pair0=2'(primary_bits>>(14-2*(dot>>1)));
                case(pair0)
                    0:index_color=color_select[3:0];
                    1:index_color={color_select[4],2'b01,(color_select[5] || color_mode[2])};
                    2:index_color={color_select[4],2'b10,(color_select[5] && !color_mode[2])};
                    3:index_color={color_select[4],2'b11,(color_select[5] || color_mode[2])};
                endcase
            end
        end
    end
    reg rgb_special,rgb_active,rgb_present,rgb_blank,rgb_force_border_black,rgb_palette_source;
    reg [5:0] rgb_border;reg [3:0] rgb_cga_border;
    always @(posedge clk)begin
        pixel_color<=index_color;rgb_special<=special;rgb_active<=draw_active;rgb_present<=present;
        rgb_blank<=draw_blank;rgb_force_border_black<=ext[7];rgb_palette_source<=palette_source;
        rgb_border<=attr[141:136];rgb_cga_border<=color_select[3:0];
    end
    always @* begin
        ega_rgb=attr[pixel_color*8 +:6];
        if(rgb_special)begin
            red=component(pixel_color[2],pixel_color[3]);green=component(pixel_color[1],pixel_color[3]);blue=component(pixel_color[0],pixel_color[3]);
            if(pixel_color==6)green=21;
        end else begin
            red=component(ega_rgb[2],ega_rgb[5]);green=component(ega_rgb[1],ega_rgb[4]);blue=component(ega_rgb[0],ega_rgb[3]);
        end
        if(!rgb_active)begin
            if(rgb_special)begin
                red=component(rgb_cga_border[2],rgb_cga_border[3]);green=component(rgb_cga_border[1],rgb_cga_border[3]);blue=component(rgb_cga_border[0],rgb_cga_border[3]);
                if(rgb_cga_border==6)green=21;
            end else begin
                red=component(rgb_border[2],rgb_border[5]);green=component(rgb_border[1],rgb_border[4]);blue=component(rgb_border[0],rgb_border[3]);
            end
        end
        if(rgb_blank || (!rgb_active && rgb_force_border_black) || (rgb_active && !rgb_present) || (!rgb_special && !rgb_palette_source))begin red=0;green=0;blue=0;end
    end
    always @(posedge clk)begin
        if(reset)begin underflow<=0;missed_pixels<=0;end
        // Attribute Address Source disables EGA output while the palette/mode
        // is programmed (the RGB path above forces black). Those hidden fetch
        // misses are not missed visible pixels. Legacy display is independent.
        else if(draw_ce && draw_active && (special || palette_source) && !present)begin underflow<=1;missed_pixels<=missed_pixels+1'b1;end
    end
    assign beam_address=display_ma;
endmodule
