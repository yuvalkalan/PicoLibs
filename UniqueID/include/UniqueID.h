#pragma once

#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "Logger.h"

/**
 * @brief Reads the factory-programmed 64-bit hardware board ID from NOR flash and prints it via Logger.
 */
void print_id();

/**
 * @brief Compares the physical hardware unique board ID against a reference ID.
 * @param id Pointer to target pico_unique_board_id_t structure to compare against.
 * @return true if hardware board ID matches the reference ID, false otherwise.
 */
bool check_id(pico_unique_board_id_t *id);
