#pragma once
#include "pico/mutex.h"

/**
 * @brief RAII lock guard for Pico SDK recursive_mutex_t.
 * 
 * Automatically locks the recursive mutex on construction and releases it when exiting scope.
 */
struct ScopedMutexRecursive
{
    recursive_mutex_t *m;
    /**
     * @brief Acquires blocking ownership of the recursive mutex.
     * @param mut Pointer to recursive_mutex_t to lock.
     */
    ScopedMutexRecursive(recursive_mutex_t *mut);
    /**
     * @brief Releases ownership of the recursive mutex upon destruction.
     */
    ~ScopedMutexRecursive();
};

/**
 * @brief RAII lock guard for Pico SDK standard mutex_t.
 * 
 * Automatically locks the mutex on construction and releases it when exiting scope.
 */
struct ScopedMutex
{
    mutex_t *m;
    /**
     * @brief Acquires blocking ownership of the standard mutex.
     * @param mut Pointer to mutex_t to lock.
     */
    ScopedMutex(mutex_t *mut);
    /**
     * @brief Releases ownership of the standard mutex upon destruction.
     */
    ~ScopedMutex();
};
