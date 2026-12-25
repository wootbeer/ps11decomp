/* Compares the C of game/ with the original, call by call. */
#include <stdbool.h>
#include <stdint.h>

void check_start(uint8_t *covered); /* covered: one byte for each ROM byte, set as code that was compared runs */
void check_exec(uint16_t addr, uint8_t op);
void check_read(uint16_t addr, uint8_t value);
void check_patch(uint8_t bank, uint16_t addr, uint8_t value); /* the ROM, for both */
void check_poke(uint16_t addr, uint8_t value);
void check_write(uint16_t addr, uint8_t value);
bool check_report(void); /* true if all was the same */

/* The whole game in C beside the original: whole.c */
extern bool whole_on;
void whole_start(void);
void whole_exec(uint16_t addr, uint8_t *covered);
void whole_log_read(uint16_t addr, uint8_t value);
uint8_t whole_read(uint8_t reg);
void whole_wait(void);
void whole_restart(void);
void whole_poke(uint16_t addr, uint8_t value);
bool whole_report(void);

int check_fuzz(unsigned calls, unsigned seed);
