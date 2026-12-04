// pl_riscv_cpu.v - Top Module to test riscv_cpu

module pl_riscv_cpu (
    input         clk, reset,
    input         Ext_MemWrite,
    input  [31:0] Ext_WriteData, Ext_DataAdr,
    output        MemWrite,
    output [31:0] WriteData, DataAdr, ReadData,
    output [31:0] PCW, Result, ALUResultW, WriteDataW
);

wire [31:0] Instr, PC;
wire [31:0] DataAdr_rv32, WriteData_rv32;   
wire [ 2:0] Store, funct3;                  
wire        MemWrite_rv32;                  


wire        MemWrite_mem;
wire [31:0] WriteData_mem, DataAdr_mem;

// instantiate processor and memories
riscv_cpu rvcpu    (clk, reset, PC, Instr,
                    MemWrite_rv32, DataAdr_rv32,
                    WriteData_rv32, ReadData, Result,
                    funct3, PCW, ALUResultW, WriteDataW);
instr_mem instrmem (PC, Instr);
data_mem  datamem  (clk, MemWrite_mem, Store, DataAdr_mem, WriteData_mem, ReadData);

//data memory inputs
assign Store         = (Ext_MemWrite && reset) ? 3'b010 : funct3;
assign MemWrite_mem  = (Ext_MemWrite && reset) ? 1'b1 : MemWrite_rv32;
assign WriteData_mem = (Ext_MemWrite && reset) ? Ext_WriteData : WriteData_rv32;
assign DataAdr_mem   = reset ? Ext_DataAdr : DataAdr_rv32;

reg MemWrite_wb;
always @(posedge clk) begin
    if (reset) MemWrite_wb <= 1'b0;
    else       MemWrite_wb <= MemWrite_rv32;
end

assign MemWrite  = MemWrite_wb;
assign WriteData = reset ? Ext_WriteData : WriteDataW;
assign DataAdr   = reset ? Ext_DataAdr   : ALUResultW;

endmodule