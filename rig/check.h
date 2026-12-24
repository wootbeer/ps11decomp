/* Compares the C of game/ with the original, call by call. */
#include <stdbool.h>
#include <stdint.h>

void check_start(uint8_t *covered); /* covered: one byte for each ROM byte, set as code that was compared runs */
void check_exec(uint16_t addr, uint8_t op);
void check_read(uint16_t addr, uint8_t value);
void check_poke(uint16_t addr, uint8_t value);
void check_write(uint16_t addr, uint8_t value);
bool check_report(void); /* true if all was the same */
int check_fuzz(unsigned calls, unsigned seed);
