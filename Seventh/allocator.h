//
// Created by slava on 07.12.2026.
//
#ifndef SEVENTH_ALLOCATOR_H
#define SEVENTH_ALLOCATOR_H

#include <stddef.h>

#pragma region INITIALIZER DATA // инициализация всех типов данных

    typedef enum allocator_fit_mode{
        ALLOCATOR_FIT_MODE_FIRST,
        ALLOCATOR_FIT_MODE_BEST,
        ALLOCATOR_FIT_MODE_WORST
    } allocator_fit_mode; // варианты веделения памяти

    typedef enum initialization_errors {
        INITIALIZATION_ERROR_ALLOCATE = 1,
        INITIALIZATION_ERROR_DEALLOCATE = 2,
        INITIALIZATION_ERROR_FIT_MODE = 3,
        INITIALIZATION_ERROR_MEMORY_ALLOCATE = 4,
        INITIALIZATION_ERROR_MEMORY_VOLUME = 5,
        INITIALIZATION_ERROR_LINK = 6,
    } initialization_errors; // ошибки возникающие при создании менеджера

    typedef enum deinitialization_errors {
        DEINITIALIZATION_ERROR_CONTEXT = 1,
        DEINITIALIZATION_ERROR_MANAGER = 2,
    } deinitialization_errors; // ошибки возникающие при удалении менеджера

    typedef void *(*allocate_implementation)(void *buffer, size_t block_size); // инициализирует тип для функции выделения памяти
    typedef void (*deallocate_implementation)(void *buffer, void *to_deallocate); // инициализирует тип для функции очищения памяти

    typedef enum allocator_block_state{
        ALLOCATOR_BLOCK_STATE_ANCILLARY,
        ALLOCATOR_BLOCK_STATE_OCCUPIED
    } allocator_block_state; // состояния блока памяти

    typedef void *allocator_context; // тип самого менеджера
    typedef void *allocator_block; // тип для блока памяти
    // данные типы нужны только для упрощения понимания структуры

#pragma endregion INITIALIZER DATA

#pragma region FUNCTIONS
int allocator_init(allocator_context init_context,
                   allocator_context *to_init,
                   allocate_implementation allocate,
                   deallocate_implementation deallocate,
                   size_t available_space_size,
                   allocator_fit_mode initial_fit_mode);
int allocator_deinit(allocator_context *to_deinit);
int allocator_malloc(allocator_context context,
                     size_t block_size,
                     allocator_block *result_target);
int allocator_free(allocator_context context,
                   allocator_block *to_deallocate);
int allocator_dump(allocator_context custom_manager,
                   void (*block_dump_callback)(
                       allocator_context custom_manager,
                       void const *block_local_address_shift,
                       size_t block_size,
                       allocator_block_state block_state));
int allocator_set_fit_mode(allocator_context target,
                           allocator_fit_mode to_set);
void *allocator_sorted_list_allocate(
    void *buffer,
    size_t block_size);
void allocator_sorted_list_deallocate(
    void *buffer,
    void *to_deallocate);
#pragma endregion FUNCTIONS

#endif //SEVENTH_ALLOCATOR_H
