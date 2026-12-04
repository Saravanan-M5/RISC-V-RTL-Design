/*
* Logic Quest (LQ): Task 3A Path Planner with Decryption
*
* Computes the shortest path on the Logic Quest arena (nodes N1..N36), with the
* line weights of Figure 1 on the Task 3A page: straight line 5, ring arcs
* 7 / 11 / 15 / 19 (inner ring to outermost ring), wavy line N1-N36 100.
*
* Inputs : current_node, next_node, is_encrypted
*   current_node     : where the bot is, 1..36. The path starts here.
*                      At the first location the bot is in the start box, N35.
*   is_encrypted = 0 : next_node is a node number.
*                      Path: current_node -> next_node.
*   is_encrypted = 1 : next_node is the 8-byte encrypted code, encrypted with
*                      PRESENT-80.
*                      Path: current_node -> the drop node in the block.
*
* Decrypted code (8 bytes, byte 0 first):
*   byte 0     : done flag (1 = last block: no pick-up after this drop)
*   byte 1..5  : message, 5 ASCII characters (0x00 = no character)
*   byte 6     : next pick-up node 1..36 (not used when the done flag is 1)
*   byte 7     : drop node 1..36 for this block
*   e.g. message "HELLO", drop at N26, then pick up at N12
*        -> 00 48 45 4C 4C 4F 0C 1A = 0048454C4C4F0C1A
*
* Outputs:
*   is_encrypted = 0 : the path from current_node to next_node.
*   is_encrypted = 1 : the message (message[]) and the path from current_node
*                      to the drop node. When the done flag is 0, the inputs
*                      for the next run are written too:
*                          IS_ENCRYPTED = 0
*                          CURRENT_NODE = the drop node
*                          NEXT_NODE    = the next pick-up node
*                      When the done flag is 1, the inputs are left as they are.
*
* Output (PC), read by test.sh line by line:
*   is_encrypted = 0     is_encrypted = 1, done = 0     is_encrypted = 1, done = 1
*   35                   Message : HELLO                Message : BYE
*   ...                  7                              7
*   7                    ...                            ...
*                        26                             26
*                        Next current_node : 26         Done
*                        Next next_node : 12
*   The path is one node per line, first node first. The message line shows
*   the non-zero message bytes as characters. The code at the end of main
*   prints all of this from message[], path_planned[], idx and the inputs
*   written for the next run.
*
* Debug prints: start every debug line with "dbg:" (see Functions Usage
*   below). test.sh and the evaluator skip the lines that start with "dbg:".
*   Any other extra line counts as part of your output and makes it wrong.
*
* PRESENT-80 (the cipher used for the encrypted codes):
*   block 64 bits, key 80 bits = A1 B2 C3 D4 E5 F6 07 18 29 3A (PRESENT_KEY_* below),
*   31 rounds. See the Task 3A page for the full description of the encryption;
*   your program has to do the reverse.
*
* Data memory ranges (used on the RISC-V CPU, Task 3B):
*   0x02000000 .. 0x0200000F : inputs
*   0x02000010 .. 0x0200001F : outputs (0x0200001C = CPU_DONE)
*   0x02000020 and up        : working memory, stack at the top
*
* Inputs  : ENCRYPTED_HI (0x02000000)  encrypted block, bytes 0..3 (first 8 hex digits)
*           ENCRYPTED_LO (0x02000004)  encrypted block, bytes 4..7 (last 8 hex digits)
*           IS_ENCRYPTED (0x02000008)  0 or 1                            } written for
*           NEXT_NODE    (0x0200000C)  next node, when IS_ENCRYPTED = 0   } the next run
*           CURRENT_NODE (0x0200000D)  current node (where the bot is)    } when done = 0
* Outputs : MESSAGE_0..4 (0x02000010 .. 0x02000014)  message, block bytes 1..5
*           NODE_POINT   (0x02000018)  every node of the path, written in order
*           CPU_DONE     (0x0200001C)  = 1 when finished
*
* Make sure you don't change anything outside the "Add your code here" sections.
*/

#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <limits.h>

// PRESENT-80 key: A1 B2 C3 D4 E5 F6 07 18 29 3A
#define PRESENT_KEY_HI  0xA1B2C3D4   // key bits 79..48
#define PRESENT_KEY_MID 0xE5F60718   // key bits 47..16
#define PRESENT_KEY_LO  0x293A       // key bits 15..0

#ifdef __linux__ // for host pc

    #include <stdio.h>

    void _put_byte(char c) { putchar(c); }

    void _put_str(char *str) {
        while (*str) {
            _put_byte(*str++);
        }
    }

    void print_output(uint8_t num) {
        if (num == 0) {
            putchar('0'); // if the number is 0, directly print '0'
            _put_byte('\n');
            return;
        }

        // convert the integer to a string
        char buffer[20];
        uint8_t index = 0;

        while (num > 0) {
            buffer[index++] = '0' + num % 10; // convert the last digit to its character representation
            num /= 10;                        // move to the next digit
        }
        // print the characters in reverse order (from right to left)
        while (index > 0) { putchar(buffer[--index]); }
        _put_byte('\n');
    }

    void _put_value(uint8_t val) { print_output(val); }

    // print a 32-bit value as 8 hex digits and a newline (e.g. the decrypted block)
    void _put_hex(uint32_t val) { printf("%08X\n", (unsigned int)val); }

    // read 16 hex digits into two 32-bit words, returns 0 if the text is not 16 hex digits
    int read_block(const char *hex, uint32_t *hi, uint32_t *lo) {
        uint32_t word[2] = { 0, 0 };
        if (hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) hex += 2;
        for (int n = 0; n < 16; n++) {
            char c = hex[n];
            uint32_t d;
            if      (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else return 0;
            word[n >> 3] = (word[n >> 3] << 4) | d;
        }
        if (hex[16] != '\0') return 0;
        *hi = word[0];
        *lo = word[1];
        return 1;
    }

    /*
     * On the PC there is no data memory at 0x02000000, so MEM32(address) is a
     * normal array (one entry per 32-bit word). On the CPU it is the real
     * data memory. Either way, MEM32(0x02000020) reads the same place.
     */
    static uint32_t pc_data_mem[128];
    #define MEM32(addr)  (pc_data_mem[((addr) - 0x02000000u) >> 2])

#else  // for the test device

    void _put_byte(char c) { }
    void _put_value(uint8_t val) { }
    void _put_hex(uint32_t val) { }
    void _put_str(char *str) { }

    #define MEM32(addr)  (*(volatile uint32_t *)(addr))

#endif

/*
Functions Usage

To print while debugging, use the functions below, not printf().
On the PC they print. On the CPU they are empty, so they cost nothing there
and the same file still builds with generatehex.sh.

for a character: _put_byte('A');                        (putchar() on the PC)
for newline:     _put_byte('\n');
for string:      _put_str("your string here");
for number:      _put_value(your_number_here);           0 to 255, then a newline
for 32 bits:     _put_hex(your_32_bit_value_here);       8 hex digits, then a newline

Start every debug line with "dbg:" and end it with a newline (_put_value
and _put_hex end the line for you). test.sh and the evaluator skip the
lines that start with "dbg:", so these prints can stay in the file you
submit. Any other line you print counts as part of your output (see
"Output (PC)" at the top) and makes it wrong.

Examples:
        _put_str("dbg: start_point = ");     _put_value(start_point);
        _put_str("dbg: end_point = ");       _put_value(end_point);
        _put_str("dbg: ENCRYPTED_HI = ");    _put_hex(ENCRYPTED_HI);    // encrypted block, bytes 0..3
        _put_str("dbg: ENCRYPTED_LO = ");    _put_hex(ENCRYPTED_LO);    // encrypted block, bytes 4..7
        _put_str("dbg: first character = "); _put_byte(message[0]); _put_byte('\n');
        _put_str("dbg: Hello World!\n");

*/

// Custom Functions

// ############# Add your code here #############

// add your own #defines and functions here
// (e.g. the PRESENT-80 decryption and the path planner)

/*
 * Low-stack design: every piece of state lives in one small static work area
 * (not on the stack), and the values that must survive a function call (loop counters,
 * the edge-pass accumulator, the path pointer, the start node) are kept there too, with
 * explicit loads and stores, so main() needs almost no saved registers.
 *
 * Work area (starts at 0x02000020 on the CPU), 60 bytes:
 *    0        START node                                  \
 *    1..36    DIST  : one distance byte per node           |  planning
 *    37..39   END, CNT, CUR                               /
 *    8..17    KEY   : 80-bit key register (decryption; overlaps DIST, which is only used later)
 *    40..47   BLK   : the decrypted 64-bit block (kept until the message is copied at the end)
 *    48..51   ACC   : edge-pass accumulator
 *    52..53   CI, CK: loop counters of the decryption
 *    56..59   PATHP : pointer to the path array
 */
#ifdef __linux__
    static uint64_t work_mem[8];                     // on the PC: an ordinary array (64 bytes)
    #define WM    ((uint8_t *) work_mem)
#else
    #define WM    ((uint8_t *) 0x02000020)           // working memory starts at 0x02000020
#endif
#define BLK   ((uint32_t *) (WM + 40))               // BLK[0] = bytes 0..3, BLK[1] = bytes 4..7
#define KEY   ((uint16_t *) (WM + 8))                // KEY[0] = bits 15..0 ... KEY[4] = bits 79..64
#define DIST  (WM)                                   // DIST[1..36]
#define START (* (volatile uint8_t *) (WM + 0))      // the start node s
#define END   (* (volatile uint8_t *) (WM + 37))     // the end node t
#define CNT   (* (volatile uint8_t *) (WM + 38))     // number of nodes in the path so far
#define CUR   (* (volatile uint8_t *) (WM + 39))     // node the walk is at (0 while finding distances)
#define ACC   (* (volatile uint32_t *) (WM + 48))
#define CI    (* (volatile uint8_t *) (WM + 52))
#define CK    (* (volatile uint8_t *) (WM + 53))
#define PATHP (* (uint8_t * volatile *) (WM + 56))

#define NOINL __attribute__((noinline))
#define INL   inline __attribute__((always_inline))   // folded into main: saves a stack frame

// ---------------------------------------------------------------------------
// PRESENT-80 decryption
// ---------------------------------------------------------------------------

// 4-bit lookup. A 16-entry table is packed into two 32-bit constants:
// entry x is nibble (x & 7) of 'lo' when x < 8, or of 'hi' when x >= 8.
static uint8_t nib(uint8_t x, uint32_t lo, uint32_t hi) {
    return (uint8_t)((((x & 8) ? hi : lo) >> ((x & 7) << 2)) & 15);
}
#define SBOX(x)   nib((x), 0xDA09B65Cu, 0x21748FE3u)   // PRESENT S-box
#define ISBOX(x)  nib((x), 0xD21C8FE5u, 0xA970364Bu)   // inverse S-box

// key register: step forward (register i-1 -> register i)
static NOINL void key_fwd(uint8_t i) {
    uint16_t *k = KEY;
    uint16_t a = k[0], b = k[1];
    // rotate the 80-bit register left by 61 bits
    k[0] = (k[1] >> 3) | ((k[2] & 7) << 13);
    k[1] = (k[2] >> 3) | ((k[3] & 7) << 13);
    k[2] = (k[3] >> 3) | ((k[4] & 7) << 13);
    k[3] = (k[4] >> 3) | ((a & 7) << 13);
    k[4] = (a >> 3)    | ((b & 7) << 13);
    // S-box on the top nibble (bits 79..76)
    k[4] = (k[4] & 0x0FFF) | ((uint16_t)SBOX(k[4] >> 12) << 12);
    // round counter i into bits 19..15
    k[0] ^= (i & 1) << 15;
    k[1] ^= i >> 1;
}

// key register: step back (register i+1 -> register i)
static NOINL void key_back(uint8_t i) {
    uint16_t *k = KEY;
    uint16_t a, b;
    k[0] ^= (i & 1) << 15;
    k[1] ^= i >> 1;
    k[4] = (k[4] & 0x0FFF) | ((uint16_t)ISBOX(k[4] >> 12) << 12);
    // rotate right by 61 bits (= left by 19)
    a = k[0]; b = k[1];
    k[0] = (k[4] << 3) | (k[3] >> 13);
    k[1] = (a << 3)    | (k[4] >> 13);
    k[4] = (k[3] << 3) | (k[2] >> 13);
    k[3] = (k[2] << 3) | (b >> 13);
    k[2] = (b << 3)    | (a >> 13);
}

// xor the round key (top 64 bits of the key register) into the block
static NOINL void add_key(void) {
    BLK[0] ^= ((uint32_t)KEY[4] << 16) | KEY[3];
    BLK[1] ^= ((uint32_t)KEY[2] << 16) | KEY[1];
}

// inverse S-box layer on the block
static NOINL void inv_s(void) {
    uint32_t w, r;
    uint8_t n, j;
    for (j = 0; j < 2; j++) {
        w = BLK[j]; r = 0;
        for (n = 0; n < 32; n += 4) r |= (uint32_t)ISBOX((w >> n) & 15) << n;
        BLK[j] = r;
    }
}

// inverse bit permutation: input bit j moves to position (4*j mod 63), bit 63 stays
static NOINL void inv_p(void) {
    uint32_t rh = BLK[0] & 0x80000000u, rl = 0, b;
    uint8_t j, s = 0;                       // s = (4*j) mod 63
    for (j = 0; j < 63; j++) {
        b = (j < 32) ? (BLK[1] >> j) : (BLK[0] >> (j - 32));
        b &= 1;
        if (s < 32) rl |= b << s;
        else        rh |= b << (s - 32);
        s += 4;
        if (s >= 63) s -= 63;
    }
    BLK[0] = rh;
    BLK[1] = rl;
}

// step 1: load the key register and the block to decrypt
static INL void present_load(uint32_t hi, uint32_t lo) {
    uint16_t *k = KEY;
    k[0] = PRESENT_KEY_LO;
    k[1] = PRESENT_KEY_MID & 0xFFFF;
    k[2] = PRESENT_KEY_MID >> 16;
    k[3] = PRESENT_KEY_HI & 0xFFFF;
    k[4] = PRESENT_KEY_HI >> 16;
    BLK[0] = hi;
    BLK[1] = lo;
}

// step 2: decrypt the block. The key schedule is run forward to the last round key,
// then stepped backwards one round at a time while decrypting.
// The loop counters CI and CK are in the work area, not in registers.
static INL void present_rounds(void) {
    CK = 31; CI = 1;
    while (CK != 0) { key_fwd(CI); CI++; CK--; }      // register 1 -> register 32
    add_key();                                         // undo the last round key (K32)
    CI = 31;
    while (CI != 0) {                                  // rounds 31 .. 1
        key_back(CI);
        inv_p();
        inv_s();
        add_key();
        CI--;
    }
}

// step 3: bytes 1..5 of the decrypted block are the message; copied into msg[0..4]
static NOINL void present_msg(uint8_t *msg) {
    msg[0] = BLK[0] >> 16;
    msg[1] = BLK[0] >> 8;
    msg[2] = BLK[0];
    msg[3] = BLK[1] >> 24;
    msg[4] = BLK[1] >> 16;
}

// ---------------------------------------------------------------------------
// Path planner: shortest path on the arena graph (Bellman-Ford, distances only)
// ---------------------------------------------------------------------------

// every edge of the arena, written once: X(node a, node b, weight)
#define EDGE_LIST(X) \
    X( 1,  4, 15) X( 1,  6, 15) X( 1,  5,  5) X( 1, 36, 100) \
    X( 2,  4,  5) X( 3,  6,  5) X( 4, 14, 15) \
    X( 5,  7, 11) X( 5,  8, 11) X( 7, 15, 11) X( 7, 10,  5) \
    X( 8, 11,  5) X( 8, 20, 11) \
    X( 9, 11,  7) X( 9, 12,  5) X(11, 19,  7) X(18, 19,  5) \
    X(13, 14,  5) X(14, 15,  5) X(13, 30, 19) \
    X(16, 17,  5) X(16, 23,  7) X(20, 21,  5) X(20, 27, 11) \
    X(22, 25,  5) X(23, 25,  7) X(23, 26,  5) X(24, 27,  5) \
    X(26, 29, 11) X(27, 29, 11) X(29, 32,  5) X(32, 28, 15) \
    X(28, 31,  5) X(31, 34,  5) X(31, 35, 19) \
    X(30, 35, 19) X(30, 33,  5)

#define INF 255     // every real distance in the arena is at most 179

/*
 * Handles ONE edge; the loop in plan_path calls it once per edge, so each edge costs only
 * a few instructions. The accumulator is ACC in the work area.
 *   e   : the edge packed into the upper bits: a << 26 | b << 20 | weight << 13
 *   ACC : bits 15..8 = u (the node the walk is at), bits 7..0 = result so far
 *   u == 0 : relax mode. Make the distances of a and b consistent with this edge;
 *            result bit 0 is set if a distance changed.
 *   u != 0 : walk mode. If this edge leads from u one step closer to the end node,
 *            the result becomes the node it leads to (the lowest node number wins a tie).
 */
static NOINL void edge(uint32_t e) {
    uint8_t *d = DIST;
    uint32_t acc = ACC;
    uint8_t a = e >> 26;
    uint8_t b = (e >> 20) & 63;
    uint8_t w = (e >> 13) & 127;
    uint8_t u = acc >> 8;
    uint8_t x = 0;

    if (u == 0) {
        if (d[a] + w < d[b]) { d[b] = d[a] + w; acc |= 1; }
        if (d[b] + w < d[a]) { d[a] = d[b] + w; acc |= 1; }
    }
    else {
        if (u == a && d[b] + w == d[u]) x = b;
        if (u == b && d[a] + w == d[u]) x = a;
        if (x && ((acc & 255) == 0 || x < (acc & 255))) acc = (acc & ~255u) | x;
    }
    ACC = acc;
}

#define EDGE(a, b, w) \
    edge(((uint32_t)(a) << 26) | ((uint32_t)(b) << 20) | ((uint32_t)(w) << 13));

// Sets up the planner for the path from START to t. Returns 0 if a node is not valid.
static NOINL uint8_t plan_init(uint8_t t, uint8_t *path) {
    uint8_t s = START, i;
    PATHP = path;
    path[0] = s;
    if (s < 1 || s > 36 || t < 1 || t > 36) return 0;
    for (i = 1; i <= 36; i++) DIST[i] = INF;     // distance of every node to t: unknown
    DIST[t] = 0;
    END = t; CNT = 1; CUR = 0;
    return 1;
}

// start of one pass over all edges: bits 15..8 = the node the walk is at (0 = finding distances)
static NOINL void start_pass(void) {
    ACC = (uint32_t)CUR << 8;
}

// end of one pass; returns 1 if another pass is needed
//   while CUR == 0 each pass improves the distances to t, until nothing changes;
//   after that each pass finds the next node on the way from s to t.
static NOINL uint8_t after_pass(void) {
    uint32_t acc = ACC;
    if (CUR == 0) {                                    // still finding distances
        if (acc & 1) return 1;                         // something changed: another pass
        CUR = START;                                   // done: start the walk
    }
    else {
        if ((acc & 255) == 0) return 0;                // no way on (cannot happen)
        CUR = acc;
        PATHP[CNT] = CUR;
        CNT++;
    }
    return !(CUR == END || CNT >= 36);
}

// Writes the path from START to t into path[] and returns the number of nodes.
// If two routes are equally short, the one through the lower node number is taken.
static INL uint8_t plan_path(uint8_t t, uint8_t *path) {
    if (!plan_init(t, path)) return 1;                 // not a valid node
    do {
        start_pass();
        EDGE_LIST(EDGE)                                // visit every edge once
    } while (after_pass());
    return CNT;
}

// ##############################################

// main function
int main(int argc, char const *argv[]) {

    #ifdef __linux__

        if (argc < 4) {
            _put_str("usage: ./Path_Planner_Dec <current_node> <next_node> <is_encrypted>\n");
            _put_str("       current_node     : where the bot is, e.g. 35 (the start box)\n");
            _put_str("       is_encrypted = 0 : next_node is a node number, e.g. 7\n");
            _put_str("       is_encrypted = 1 : next_node is the encrypted code, 16 hex digits\n");
            return 1;
        }
        uint8_t  CURRENT_NODE        = atoi(argv[1]);
        uint8_t  IS_ENCRYPTED        = atoi(argv[3]);
        uint8_t  NEXT_NODE           = 0;
        uint32_t ENCRYPTED_HI        = 0;
        uint32_t ENCRYPTED_LO        = 0;
        if (IS_ENCRYPTED) {
            if (!read_block(argv[2], &ENCRYPTED_HI, &ENCRYPTED_LO)) {
                _put_str("with is_encrypted = 1, next_node must be exactly 16 hex digits\n");
                return 1;
            }
        }
        else {
            NEXT_NODE = atoi(argv[2]);
        }
        uint8_t MESSAGE_0           = 0;
        uint8_t MESSAGE_1           = 0;
        uint8_t MESSAGE_2           = 0;
        uint8_t MESSAGE_3           = 0;
        uint8_t MESSAGE_4           = 0;
        uint8_t NODE_POINT          = 0;
        uint8_t CPU_DONE            = 0;

    #else
        // Address value of variables are updated for RISC-V Implementation
        // inputs: 0x02000000 .. 0x0200000F
        #define ENCRYPTED_HI        (* (volatile uint32_t * ) 0x02000000)
        #define ENCRYPTED_LO        (* (volatile uint32_t * ) 0x02000004)
        #define IS_ENCRYPTED        (* (volatile uint8_t  * ) 0x02000008)
        #define NEXT_NODE           (* (volatile uint8_t  * ) 0x0200000c)
        #define CURRENT_NODE        (* (volatile uint8_t  * ) 0x0200000d)
        // outputs: 0x02000010 .. 0x0200001F
        #define MESSAGE_0           (* (volatile uint8_t  * ) 0x02000010)
        #define MESSAGE_1           (* (volatile uint8_t  * ) 0x02000011)
        #define MESSAGE_2           (* (volatile uint8_t  * ) 0x02000012)
        #define MESSAGE_3           (* (volatile uint8_t  * ) 0x02000013)
        #define MESSAGE_4           (* (volatile uint8_t  * ) 0x02000014)
        #define NODE_POINT          (* (volatile uint8_t  * ) 0x02000018)
        #define CPU_DONE            (* (volatile uint8_t  * ) 0x0200001c)

    #endif

    // read once here: for the next run, the program may write IS_ENCRYPTED = 0
    uint8_t is_encrypted = IS_ENCRYPTED;

    // the message: bytes 1..5 of the decrypted block (0x00 = no character)
    uint8_t message[5] = { 0, 0, 0, 0, 0 };

    // array to store the planned path
    uint8_t path_planned[40];
    // index to keep track of the path_planned array
    uint8_t idx = 0;

    uint8_t start_point = CURRENT_NODE;   // where the bot is
    uint8_t end_point   = 0;              // where the bot goes

    // ############# Add your code here #############

    // set path_planned[] and idx, message[] when is_encrypted = 1, and the
    // inputs for the next run (see Outputs at the top of this file)

    START = start_point;                 // kept in the work area from here on (not in a register)

    if (is_encrypted) {
        present_load(ENCRYPTED_HI, ENCRYPTED_LO);
        present_rounds();
        // byte 0 = done flag, byte 6 = next pick-up, byte 7 = drop node
        end_point = BLK[1];                         // drop node
        if ((BLK[0] >> 24) == 0) {                  // done flag 0: set up the next move (drop -> next pick-up)
            IS_ENCRYPTED = 0;
            NEXT_NODE    = BLK[1] >> 8;             // next pick-up node
            CURRENT_NODE = end_point;               // the bot will be at the drop node
        }
    }
    else {
        end_point = NEXT_NODE;
    }

    idx = plan_path(end_point, path_planned);

    // the message is copied last, straight from the saved block (it is not kept in registers)
    if (is_encrypted) present_msg(message);

    // ##############################################

    // the message bytes are written into data memory (encrypted block only).
    if (is_encrypted) {
        MESSAGE_0 = message[0];
        MESSAGE_1 = message[1];
        MESSAGE_2 = message[2];
        MESSAGE_3 = message[3];
        MESSAGE_4 = message[4];
    }
    // the node values are written into data memory sequentially.
    for (int i = 0; i < idx; ++i) {
        NODE_POINT = path_planned[i];
    }
    // Path Planning Computation Done Flag
    CPU_DONE = 1;

    #ifdef __linux__    // for host pc: the output test.sh reads (see "Output (PC)" at the top)

        if (is_encrypted) {
            _put_str("Message : ");
            for (int i = 0; i < 5; ++i) {
                if (message[i]) _put_byte(message[i]);
            }
            _put_byte('\n');
        }
        for (int i = 0; i < idx; ++i) {
            _put_value(path_planned[i]);
        }
        if (is_encrypted) {
            if (IS_ENCRYPTED == 0) {            // the inputs written for the next run
                _put_str("Next current_node : ");
                _put_value(CURRENT_NODE);
                _put_str("Next next_node : ");
                _put_value(NEXT_NODE);
            }
            else {
                _put_str("Done\n");
            }
        }

    #endif

    return 0;
}