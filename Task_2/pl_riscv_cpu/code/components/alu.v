
// alu.v - ALU module


module alu #(parameter WIDTH = 32) (
    input       [WIDTH-1:0] a, b,       // operands
    input       [3:0] alu_ctrl,         // ALU control
    output reg  [WIDTH-1:0] alu_out,    // ALU output
    output      zero,LT,                // zero flag
	 output reg  LTS                   
);

always @(a, b, alu_ctrl) begin
    casez (alu_ctrl)
        4'b0000:  alu_out <= a + b;       // ADD
        4'b0001:  alu_out <= a + ~b + 1;  // SUB
        4'b0010:  alu_out <= a & b;       // AND
        4'b0011:  alu_out <= a | b;       // OR
        4'b0101:  begin                   // SLT
                     if (a[31] != b[31]) alu_out <= a[31] ? 32'b1 : 32'b0;
                     else alu_out <= a < b ? 32'b1 : 32'b0;
                 end
		  4'b0100:  alu_out <= (a << b[4:0]); //SLL
		  4'b0110:  alu_out <= (a ^ b);       // XOR
		  4'b0111:  alu_out <= (a < b) ? 32'b1 : 32'b0; // SLTIU,SLTI
		  4'b1000:  begin 
		               if (a[31])
							    alu_out <= ((a >> b[4:0])|(~(32'hFFFFFFFF >> b[4:0]))); // SRAI
							else 
							    alu_out <= (a >> b[4:0]);
					   end
		  4'b1001:  alu_out <= (a >> b[4:0]); // SRLI

        default: alu_out = 0;
    endcase
end

assign zero = (alu_out == 0) ? 1'b1 : 1'b0;
assign LT   = a < b ? 1'b1 : 1'b0; //blt
always @(*) begin 
   if (a[31] != b[31]) LTS = a[31] ? 1'b1 : 1'b0;

   else LTS = a < b ? 1'b1 : 1'b0; 
end

endmodule