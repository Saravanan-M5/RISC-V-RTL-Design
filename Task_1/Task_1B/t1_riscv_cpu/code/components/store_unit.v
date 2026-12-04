module store_unit (
    input        clk,
    input        wr_en,
    input [31:0] addr,
    input [31:0] write_data,
    input [2:0]  funct3,
    output [31:0] mem_read_data,
    output [31:0] mem_write_data
);

wire [31:0] old_data;
reg  [31:0] store_data;


// Access data memory
data_mem dm (
    clk,
    wr_en,
    addr,
    store_data,
    old_data
);


// Read-modify-write
always @(*) begin

    // Default = SW
    store_data = write_data;

    case (funct3)

        // SB
        3'b000: begin
            case (addr[1:0])

                2'b00:
                    store_data = {
                        old_data[31:8],
                        write_data[7:0]
                    };

                2'b01:
                    store_data = {
                        old_data[31:16],
                        write_data[7:0],
                        old_data[7:0]
                    };

                2'b10:
                    store_data = {
                        old_data[31:24],
                        write_data[7:0],
                        old_data[15:0]
                    };

                2'b11:
                    store_data = {
                        write_data[7:0],
                        old_data[23:0]
                    };

            endcase
        end

        // SH
        3'b001: begin
            case (addr[1:0])

                2'b00:
                    store_data = {
                        old_data[31:16],
                        write_data[15:0]
                    };

                2'b10:
                    store_data = {
                        write_data[15:0],
                        old_data[15:0]
                    };

                default:
                    store_data = write_data;

            endcase
        end

        // SW
        3'b010: begin
            store_data = write_data;
        end

        default: begin
            store_data = write_data;
        end

    endcase
end


assign mem_read_data  = old_data;
assign mem_write_data = store_data;

endmodule