module load_unit (
    input  [31:0] mem_data,
    input  [1:0]  addr,
    input  [2:0]  funct3,
    output reg [31:0] load_data
);

always @(*) begin
    
    load_data = 32'b0;
	 case (funct3)

        // LB
        3'b000:
            case (addr)
                2'b00: load_data = {{24{mem_data[7]}},  mem_data[7:0]};
                2'b01: load_data = {{24{mem_data[15]}}, mem_data[15:8]};
                2'b10: load_data = {{24{mem_data[23]}}, mem_data[23:16]};
                2'b11: load_data = {{24{mem_data[31]}}, mem_data[31:24]};
            endcase

        // LH
        3'b001:
            case (addr)
                2'b00: load_data = {{16{mem_data[15]}}, mem_data[15:0]};
                2'b10: load_data = {{16{mem_data[31]}}, mem_data[31:16]};
                default: load_data = 32'b0;
            endcase

        // LW
        3'b010:
            load_data = mem_data;

        // LBU
        3'b100:
            case (addr)
                2'b00: load_data = {24'b0, mem_data[7:0]};
                2'b01: load_data = {24'b0, mem_data[15:8]};
                2'b10: load_data = {24'b0, mem_data[23:16]};
                2'b11: load_data = {24'b0, mem_data[31:24]};
            endcase

        // LHU
        3'b101:
		  
            case (addr)
				    
                2'b00: load_data = {16'b0, mem_data[15:0]};
                2'b10: load_data = {16'b0, mem_data[31:16]};
                default:begin
					 end
            endcase

        default:
            load_data = 32'b0;

    endcase
end

endmodule