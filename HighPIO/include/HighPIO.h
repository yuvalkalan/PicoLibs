#pragma once
#include "hardware/pio.h"

/**
 * @brief Loads a PIO program only if it hasn't already been loaded into this PIO block's memory.
 * 
 * Searches an internal cache for the program pointer and PIO instance. If already loaded,
 * returns the existing instruction memory offset; otherwise loads the program and records its offset.
 * 
 * @param pio Hardware PIO block instance (pio0 or pio1).
 * @param program Pointer to compiled PIO program structure.
 * @return Memory offset where the program resides in the PIO block.
 */
uint pio_add_program_once(PIO pio, const pio_program_t *program);

/**
 * @brief Removes a program from hardware PIO instruction memory and invalidates its cache entry.
 * 
 * Uses a swap-and-pop technique to cleanly free instruction space.
 * 
 * @param pio Hardware PIO block instance (pio0 or pio1).
 * @param program Pointer to compiled PIO program structure.
 * @return true if program was found and removed, false if not found.
 */
bool pio_remove_program_cached(PIO pio, const pio_program_t *program);