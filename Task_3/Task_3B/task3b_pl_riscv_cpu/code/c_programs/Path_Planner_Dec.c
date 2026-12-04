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
 * Everything below uses 32-bit integers only: no uint64_t, no lookup tables
 * in memory, and no multiply / divide / modulo, so it needs no library
 * routines on the small RISC-V CPU.
 */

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

// inverse S-box layer on one 32-bit word (8 nibbles)
static uint32_t inv_s(uint32_t w) {
    uint32_t r = 0;
    uint8_t n;
    for (n = 0; n < 32; n += 4) {
        r |= (uint32_t)ISBOX((w >> n) & 15) << n;
    }
    return r;
}

// inverse bit permutation: input bit j moves to position (4*j mod 63), bit 63 stays
static void inv_p(uint32_t *h, uint32_t *l) {
    uint32_t rh = 0, rl = 0, b;
    uint8_t j, s = 0;                       // s = (4*j) mod 63
    for (j = 0; j < 63; j++) {
        b = (j < 32) ? (*l >> j) : (*h >> (j - 32));
        b &= 1;
        if (s < 32) rl |= b << s;
        else        rh |= b << (s - 32);
        s += 4;
        if (s >= 63) s -= 63;
    }
    rh |= (*h & 0x80000000u);
    *h = rh;
    *l = rl;
}

/*
 * Decrypts the 64-bit block (*h:*l) in place.
 * k[5] is scratch memory for the 80-bit key register, 16 bits per entry:
 * k[0] = bits 15..0 ... k[4] = bits 79..64.
 * The key schedule is run forward to the last round key, then stepped
 * backwards one round at a time while decrypting.
 */
static void present_decrypt(uint16_t *k, uint32_t *h, uint32_t *l) {
    uint16_t a, b, c, d, e;
    uint8_t i;

    k[0] = PRESENT_KEY_LO;
    k[1] = PRESENT_KEY_MID & 0xFFFF;
    k[2] = PRESENT_KEY_MID >> 16;
    k[3] = PRESENT_KEY_HI & 0xFFFF;
    k[4] = PRESENT_KEY_HI >> 16;

    // forward: register 1 -> register 32
    for (i = 1; i < 32; i++) {
        a = k[0]; b = k[1];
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

    // undo the last round key (K32 = top 64 bits of register 32)
    *h ^= ((uint32_t)k[4] << 16) | k[3];
    *l ^= ((uint32_t)k[2] << 16) | k[1];

    // rounds 31 .. 1
    for (i = 31; i >= 1; i--) {
        // step the key register back: register i+1 -> register i
        k[0] ^= (i & 1) << 15;
        k[1] ^= i >> 1;
        k[4] = (k[4] & 0x0FFF) | ((uint16_t)ISBOX(k[4] >> 12) << 12);
        a = k[0]; b = k[1]; c = k[2]; d = k[3]; e = k[4];
        // rotate right by 61 bits (= left by 19)
        k[0] = (e << 3) | (d >> 13);
        k[1] = (a << 3) | (e >> 13);
        k[2] = (b << 3) | (a >> 13);
        k[3] = (c << 3) | (b >> 13);
        k[4] = (d << 3) | (c >> 13);

        inv_p(h, l);
        *h = inv_s(*h);
        *l = inv_s(*l);
        *h ^= ((uint32_t)k[4] << 16) | k[3];    // K_i
        *l ^= ((uint32_t)k[2] << 16) | k[1];
    }
}

// ---------------------------------------------------------------------------
// Path planner: shortest path on the arena graph (Bellman-Ford)
// The edge list is in the code itself, so it needs no table in memory.
// ---------------------------------------------------------------------------

// Working memory (data memory used by this program): 38 bytes, starting at 0x02000020.
// The decryption keeps its 10-byte key register here and the path planner keeps one
// distance byte per node (37 bytes) here. The two are never needed at the same time.
#ifdef __linux__
    static uint16_t work_mem[19];                    // on the PC: an ordinary array
    #define WORK  ((uint16_t *) work_mem)
#else
    #define WORK  ((uint16_t *) 0x02000020)          // working memory starts at 0x02000020
#endif
#define DIST  ((uint8_t *) WORK)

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
 * Handles ONE edge. This function is the only place that knows what to do with an edge;
 * scan() calls it once per edge, so each edge costs only a couple of instructions.
 *
 * e   : the edge packed into the upper bits: a << 26 | b << 20 | weight << 13
 * acc : bits 15..8 = u, bits 7..0 = result so far
 *
 *   u == 0 : relax mode. Make the distances of a and b consistent with this edge;
 *            result bit 0 is set if a distance changed.
 *   u != 0 : walk mode. If this edge leads from u one step closer to the end node,
 *            the result becomes the node it leads to (the lowest node number wins a tie).
 */
static uint32_t __attribute__((noinline)) edge(uint32_t acc, uint32_t e) {
    uint8_t *d = DIST;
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
    return acc;
}

#define EDGE(a, b, w) \
    acc = edge(acc, ((uint32_t)(a) << 26) | ((uint32_t)(b) << 20) | ((uint32_t)(w) << 13));

// visit every edge of the arena once
static uint32_t scan(uint32_t acc) {
    EDGE_LIST(EDGE)
    return acc;
}

// Writes the path from s to t into path[] and returns the number of nodes.
// If two routes are equally short, the one through the lower node number is taken.
static inline __attribute__((always_inline)) uint8_t plan_path(uint8_t s, uint8_t t, uint8_t *path) {   // inlined: saves one stack frame
    uint8_t *d = DIST;
    uint8_t i, n = 1, u;
    uint32_t r;

    path[0] = s;
    if (s < 1 || s > 36 || t < 1 || t > 36) return 1;      // not a valid node

    // distance of every node to the end node t
    for (i = 1; i <= 36; i++) d[i] = INF;
    d[t] = 0;
    while (scan(0) & 1) { }

    // walk from s towards t, always to a neighbour that is closer to t
    for (u = s; u != t; ) {
        r = scan((uint32_t)u << 8) & 255;
        if (r == 0) break;
        u = r;
        path[n++] = u;
    }
    return n;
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

    if (is_encrypted) {
        uint32_t dh = ENCRYPTED_HI;      // decrypted bytes 0..3
        uint32_t dl = ENCRYPTED_LO;      // decrypted bytes 4..7
        present_decrypt(WORK, &dh, &dl);

        // byte 0 = done flag, bytes 1..5 = message, byte 6 = next pick-up, byte 7 = drop
        message[0] = dh >> 16;
        message[1] = dh >> 8;
        message[2] = dh;
        message[3] = dl >> 24;
        message[4] = dl >> 16;
        end_point  = dl;                 // drop node

        if ((dh >> 24) == 0) {           // done flag 0: set up the next move (drop -> next pick-up)
            IS_ENCRYPTED = 0;
            NEXT_NODE    = dl >> 8;      // next pick-up node
            CURRENT_NODE = end_point;    // the bot will be at the drop node
        }
    }
    else {
        end_point = NEXT_NODE;
    }

    idx = plan_path(start_point, end_point, path_planned);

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