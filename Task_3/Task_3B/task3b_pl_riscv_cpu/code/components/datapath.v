module datapath (
    input         clk, reset,
    input  [1:0]  ResultSrc,
    input         ALUSrc, RegWrite,
    input  [1:0]  ImmSrc,
    input  [3:0]  ALUControl,
    input         Branch, Jump, Jalr,
    output reg [31:0] PC,
    input  [31:0] Instr,
    output [31:0] Mem_WrAddr, Mem_WrData,
    input  [31:0] ReadData,
    output [31:0] Result,
    output reg [31:0] PCW, ALUResultW, WriteDataW,
    input         MemWrite,
    output reg [31:0] InstrD,
    output reg    MemWriteM,
    output reg    MemWriteW,
    output [2:0]  Mem_funct3
);
 
// IF
wire [31:0] PCPlus4, PCNext, PCJalr;
wire        StallF, StallD, FlushD, FlushE;
 
// ID
reg  [31:0] PCD;
wire [31:0] PCPlus4D;                         
wire [4:0]  Rs1D = InstrD[19:15];
wire [4:0]  Rs2D = InstrD[24:20];
wire [4:0]  RdD  = InstrD[11:7];
wire [2:0]  funct3D = InstrD[14:12];
wire [31:0] RF_RD1, RF_RD2, RD1D, RD2D, ImmExtD, AuiPCD, lAuiPCD, AltD;
 
// EX
reg  [31:0] PCE, AltE, RD1E, RD2E, ImmExtE;
reg  [4:0]  Rs1E, Rs2E, RdE;
reg  [2:0]  funct3E;
reg         RegWriteE, MemWriteE, JumpE, BranchE, JalrE, ALUSrcE;
reg  [1:0]  ResultSrcE;
reg  [3:0]  ALUControlE;
reg  [1:0]  ForwardAE, ForwardBE;
wire [31:0] SrcAE, WriteDataE, SrcBE, ALUResultE, PCTargetE, ForwardValM;
wire        Zero, LT, LTS, TakeBranch, PCSrcE;
 
// MEM
reg  [31:0] ALUResultM, WriteDataM, PCM;
reg  [4:0]  RdM;
reg  [2:0]  funct3M;
reg         RegWriteM;
reg  [1:0]  ResultSrcM;
wire [31:0] ResultM;
 
// WB
reg  [31:0] ResultW;
reg  [4:0]  RdW;
reg         RegWriteW;
 

// IF stage

mux2 #(32)  pcmux   (PCPlus4, PCTargetE, PCSrcE, PCNext);
mux2 #(32)  jalrmux (PCNext, {ALUResultE[31:1], 1'b0}, JalrE, PCJalr);

 
always @(posedge clk) begin
    if (reset)         PC <= 32'b0;
    else if (!StallF)  PC <= PCJalr;           
end
 
adder       pcadd4 (PC, 32'd4, PCPlus4);
 

// Pipeline register 1: IF/ID   
always @(posedge clk) begin
    if (reset || FlushD) begin
        InstrD <= 32'h00000013;                 
        PCD    <= 32'b0;
    end else if (!StallD) begin
        InstrD <= Instr;
        PCD    <= PC;
    end
end
 

// ID stage

reg_file    rf  (clk, RegWriteW, Rs1D, Rs2D, RdW, Result, RF_RD1, RF_RD2);
 
assign RD1D = (RegWriteW && (RdW != 5'b0) && (RdW == Rs1D)) ? Result : RF_RD1;
assign RD2D = (RegWriteW && (RdW != 5'b0) && (RdW == Rs2D)) ? Result : RF_RD2;
 
imm_extend  ext (InstrD[31:7], ImmSrc, ImmExtD);
 
adder #(32) pcadd4d    (PCD, 32'd4, PCPlus4D);
adder #(32) auipcadder ({InstrD[31:12], 12'b0}, PCD, AuiPCD);
mux2  #(32) lauipcmux  (AuiPCD, {InstrD[31:12], 12'b0}, InstrD[5], lAuiPCD);
 

mux2  #(32) altmux     (PCPlus4D, lAuiPCD, ResultSrc[0], AltD);
 

// Pipeline register 2: ID/EX

always @(posedge clk) begin
    if (reset || FlushE) begin
        PCE <= 32'b0;  
		  AltE <= 32'b0;
        RD1E <= 32'b0; 
		  RD2E <= 32'b0; 
		  ImmExtE <= 32'b0;
        Rs1E <= 5'b0;  
		  Rs2E <= 5'b0;  
		  RdE <= 5'b0;
        funct3E <= 3'b0;
        RegWriteE <= 1'b0; 
		  MemWriteE <= 1'b0; 
		  JumpE <= 1'b0;
        BranchE <= 1'b0;   
		  JalrE <= 1'b0;     
		  ALUSrcE <= 1'b0;
        ResultSrcE <= 2'b0; 
		  ALUControlE <= 4'b0;
    end else begin
        PCE <= PCD;  
		  AltE <= AltD;
        RD1E <= RD1D; 
		  RD2E <= RD2D; 
		  ImmExtE <= ImmExtD;
        Rs1E <= Rs1D; 
		  Rs2E <= Rs2D; 
		  RdE <= RdD;
        funct3E <= funct3D;
        RegWriteE <= RegWrite; 
		  MemWriteE <= MemWrite; 
		  JumpE <= Jump;
        BranchE <= Branch;     
		  JalrE <= Jalr;         
		  ALUSrcE <= ALUSrc;
        ResultSrcE <= ResultSrc; 
		  ALUControlE <= ALUControl;
    end
end
 

// EX stage

assign ForwardValM = ALUResultM;
 
// 00 = ID/EX value, 01 = WB result, 10 = MEM value
mux4 #(32)  fwdA (RD1E, Result, ForwardValM, 32'b0, ForwardAE, SrcAE);
mux4 #(32)  fwdB (RD2E, Result, ForwardValM, 32'b0, ForwardBE, WriteDataE);

 
mux2 #(32)  srcbmux (WriteDataE, ImmExtE, ALUSrcE, SrcBE);
alu         alu (SrcAE, SrcBE, ALUControlE, ALUResultE, Zero, LT, LTS);
 
branching_unit bu (funct3E, Zero, LT, LTS, ALUResultE[31], TakeBranch);
 
adder       pcaddbranch (PCE, ImmExtE, PCTargetE);
 
assign PCSrcE = (BranchE & TakeBranch) | JumpE | JalrE;
 

// Hazard unit (inline)

always @(*) begin
    ForwardAE = 2'b00;
    if      (RegWriteM && (RdM != 5'b0) && (RdM == Rs1E)) ForwardAE = 2'b10;
    else if (RegWriteW && (RdW != 5'b0) && (RdW == Rs1E)) ForwardAE = 2'b01;
 
    ForwardBE = 2'b00;
    if      (RegWriteM && (RdM != 5'b0) && (RdM == Rs2E)) ForwardBE = 2'b10;
    else if (RegWriteW && (RdW != 5'b0) && (RdW == Rs2E)) ForwardBE = 2'b01;
end
 
wire lwStall = (ResultSrcE == 2'b01) && (RdE != 5'b0) &&
               ((RdE == Rs1D) || (RdE == Rs2D));
 
assign StallF = lwStall;
assign StallD = lwStall;
assign FlushD = PCSrcE;
assign FlushE = lwStall | PCSrcE;
 

// Pipeline register 3: EX/MEM

always @(posedge clk) begin
    if (reset) begin
        ALUResultM <= 32'b0; 
		  WriteDataM <= 32'b0; 
		  PCM <= 32'b0;
        RdM <= 5'b0; 
		  funct3M <= 3'b0;
        RegWriteM <= 1'b0; 
		  MemWriteM <= 1'b0; 
		  ResultSrcM <= 2'b0;
    end else begin
        ALUResultM <= ResultSrcE[1] ? AltE : ALUResultE;
		  WriteDataM <= WriteDataE;
		  PCM <= PCE;
        RdM <= RdE; 
		  funct3M <= funct3E;
        RegWriteM <= RegWriteE; 
		  MemWriteM <= MemWriteE; 
		  ResultSrcM <= ResultSrcE;
    end
end
 

// MEM stage

assign Mem_WrAddr = ALUResultM;
assign Mem_WrData = WriteDataM;
assign Mem_funct3 = funct3M;
 

mux2 #(32) resultmux (ALUResultM, ReadData, (ResultSrcM == 2'b01), ResultM);
 

// Pipeline register 4: MEM/WB

always @(posedge clk) begin
    if (reset) begin
        ResultW <= 32'b0;
        ALUResultW <= 32'b0; 
		  WriteDataW <= 32'b0; 
		  PCW <= 32'b0;
        RdW <= 5'b0; 
		  RegWriteW <= 1'b0; 
		  MemWriteW <= 1'b0;
    end else begin
        ResultW <= ResultM;
        ALUResultW <= ALUResultM; 
		  WriteDataW <= WriteDataM; 
		  PCW <= PCM;
        RdW <= RdM; 
		  RegWriteW <= RegWriteM; 
		  MemWriteW <= MemWriteM;
    end
end
 

// WB stage

assign Result = ResultW;
 
endmodule
