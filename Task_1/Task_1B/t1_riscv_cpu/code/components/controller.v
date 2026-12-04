
// controller.v - controller for RISC-V CPU

module controller (
    input [6:0]  op,
    input [2:0]  funct3,
    input        funct7b5,
    input        Zero,LT,LTS,
    output [1:0] ResultSrc,
    output       MemWrite,
    output       PCSrc, 
    output       ALUSrc,RegWrite, Jump, Jalr,
    output [1:0] ImmSrc,
    output [3:0] ALUControl
);

wire [1:0] ALUOp;
wire       Branch, Branchtaken;



main_decoder    md (op, ResultSrc, MemWrite, Branch,
                    ALUSrc, RegWrite, Jump, Jalr, ImmSrc, ALUOp);

alu_decoder     ad (op[5], funct3, funct7b5, ALUOp, ALUControl);


// for jump and branch

assign Branchtaken = (Branch &(
       (funct3 == 3'b000 &&  Zero) ||
       (funct3 == 3'b001 && !Zero) ||
		 (funct3 == 3'b100 && LTS) ||
		 (funct3 == 3'b110 && LT) || 
		 (funct3 == 3'b101 && !LTS) ||
		 (funct3 == 3'b111 && !LT)
    ));

assign PCSrc = Branchtaken| Jump ;
  
endmodule

