
// datapath.v
module datapath (
    input         clk, reset,
    input [1:0]   ResultSrc,
    input         PCSrc, ALUSrc,
    input         RegWrite,
    input [1:0]   ImmSrc,
	 input         Jalr,
    input [3:0]   ALUControl,
    output        Zero,LT,LTS,
    output [31:0] PC,
    input  [31:0] Instr,
    output [31:0] Mem_WrAddr, Mem_WrData,
    input  [31:0] ReadData,
    output [31:0] Result
);

wire [31:0] PCNext, PCPlus4, PCTarget, AuiPC, LauiPCResult, PCJalr;
wire [31:0] ImmExt, SrcA, SrcB, WriteData, ALUResult, Load_Data;



// next PC logic
mux2 #(32)     pcmux(PCPlus4, PCTarget, PCSrc, PCNext);
mux2 #(32)     jalrmux(PCNext, ALUResult, Jalr, PCJalr);

reset_ff #(32) pcreg(clk, reset, PCJalr, PC);
adder          pcadd4(PC, 32'd4, PCPlus4);
adder          pcaddbranch(PC, ImmExt, PCTarget);

// register file logic
reg_file       rf (clk, RegWrite, Instr[19:15], Instr[24:20], Instr[11:7], Result, SrcA, WriteData);
imm_extend     ext (Instr[31:7], ImmSrc, ImmExt);

// ALU logic
mux2 #(32)     srcbmux(WriteData, ImmExt, ALUSrc, SrcB);
alu            alu (SrcA, SrcB, ALUControl, ALUResult, Zero, LT, LTS);

adder #(32)    auipcadder({Instr[31:12],12'b0}, PC, AuiPC);
mux2  #(32)    lauipcmux( AuiPC, {Instr[31:12], 12'b0}, Instr[5], LauiPCResult);

//Result source



load_unit      lu(ReadData, ALUResult, Instr[14:12], Load_Data);
mux4 #(32)     resultmux(ALUResult,Load_Data, PCPlus4, LauiPCResult, ResultSrc, Result);

assign Mem_WrData = WriteData;
assign Mem_WrAddr = ALUResult;



endmodule



