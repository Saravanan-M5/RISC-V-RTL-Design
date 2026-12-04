
// branching_unit.v - logic for branching in execute stage

module branching_unit (
    input [2:0] funct3,
    input       Zero, LT, LTS, ALUR31,
    output reg  Branch
);

initial begin
    Branch = 1'b0;
end

always @(*) begin
    case (funct3)
        3'b000: Branch =    Zero; // beq
        3'b001: Branch =   !Zero; // bne
        3'b100: Branch =     LTS; // blt
		  3'b101: Branch = !ALUR31; // bge
		  3'b110: Branch =      LT; // bltu
		  3'b111: Branch =    !LTS; // bgeu
        default: Branch = 1'b0;
    endcase
end

endmodule