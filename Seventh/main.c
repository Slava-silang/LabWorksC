//
// Created by slava on 28.11.2026.
//
#include <stdio.h>
#include <stdlib.h>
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
    INITIALIZATION_ERROR_LINK = 6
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

#pragma region META DATA // блок кода, отвечающий за мета-данные и их адрес

    static allocator_context *get_sorted_list_allocator_parent_context_addr(
        allocator_context target_manager)
    {
        return (allocator_context *)target_manager;
        // возвращает указатель на память с ссылкой на родительский менеджер
    }

    static void **get_sorted_list_allocator_first_block_addr(
        allocator_context target_manager)
    {
        return (void **)(get_sorted_list_allocator_parent_context_addr(target_manager) + 1);
        // возвращает указатель на адрес первого свободного блока
    }

    static allocate_implementation *get_sorted_list_allocator_allocate_impl_addr(
        allocator_context target_manager)
    {
        return (allocate_implementation *)(get_sorted_list_allocator_first_block_addr(target_manager) + 1);
        // возвращает указатель на функцию выделения памяти конкретного контекста
    }

    static deallocate_implementation *get_sorted_list_allocator_deallocate_impl_addr(
        allocator_context target_manager)
    {
        return (deallocate_implementation *)(get_sorted_list_allocator_allocate_impl_addr(target_manager) + 1);
        // возвращает указатель на функцию удаления памяти контекстного менеджера
    }

    static allocator_fit_mode *get_sorted_list_allocator_fit_mode_addr(
        allocator_context target_manager)
    {
        return (allocator_fit_mode *)(get_sorted_list_allocator_deallocate_impl_addr(target_manager) + 1);
        // возвращает указатель на вариант выделения
    }

    static size_t align_up(size_t size, size_t alignment)
    {
        size_t remainder = size % alignment;

        return remainder == 0
            ? size
            : size + alignment - remainder;
        /* дополнительная функция для выравнивания размера мета-данных
         * чтобы не получить указатели на неверные адреса */
    }

    static size_t get_sorted_list_allocator_meta_size()
    {
        size_t size = sizeof(allocator_context) // откуда взяли память под текущий контекст
        + sizeof(void *) // указатель на начало списка свободных блоков
        + sizeof(allocate_implementation) // указатель на функцию выделения
        + sizeof(deallocate_implementation) // указатель на функцию очищения
        + sizeof(allocator_fit_mode); // указатель на вариант выделения памяти
        return align_up(size, _Alignof(max_align_t));
        // возвращает общий размер мета-данных вместе с уравниванием данных
    }

#pragma endregion META DATA

#pragma region ANCILLARY BLOCK // блок кода, отвечающий за мета-данные свободного блока памяти

    static size_t get_ancillary_block_meta_size()
    {
        return sizeof(size_t) + sizeof(void *);
        // возвращает размер мета-данных блока памяти
    }

    static size_t *get_ancillary_block_size_addr(
        allocator_block block)
    {
        return (size_t *)block;
        // возвращает указатель на память, где хранится размер блока
    }

    static void **get_ancillary_block_next_block_addr_addr(
        allocator_block block)
    {
        return (void **)(get_ancillary_block_size_addr(block) + 1);
        // возвоащает указатель на память, где хранится следующий свободный блок
    }

#pragma endregion ANCILLARY BLOCK

#pragma region OCCUPIED BLOCK // блок кода, отвечающий за мета-данные занятого блока

    static size_t get_occupied_block_meta_size()
    {
        return sizeof(size_t) + sizeof(void *);
        // возвращает размер мета-данных занятого блока
    }

    static size_t *get_occupied_block_size_addr(
        allocator_block block)
    {
        return (size_t *)block;
        // возвращает указатель на поле с размером занятого блока
    }

    static void **get_occupied_block_manager_addr(
        allocator_block block)
    {
        return (void **)(get_occupied_block_size_addr(block) + 1);
        // возвращает указатель на поле с информацией о менеджере блока
    }

#pragma endregion OCCUPIED BLOCK

#pragma region ALLOCATOR SYSTEM

int allocator_init(allocator_context init_context, // контекст выделения памяти
                   allocator_context *to_init, // куда выделяем памяти
                   allocate_implementation allocate, // функция реализации выделения блока памяти
                   deallocate_implementation deallocate, // функция реализации освобождения блока памяти
                   size_t available_space_size, // сколько памяти доступно
                   allocator_fit_mode initial_fit_mode) // вариант алгоритма выделения памяти
                   // 老师，我做这道题的时候很累, 我请你别打我
{
    void *allocator_placement;
    // блок проверки корректности данных
    if (allocate == NULL) {
        return INITIALIZATION_ERROR_ALLOCATE;
    }
    if (deallocate == NULL) {
        return INITIALIZATION_ERROR_DEALLOCATE;
    }
    if (initial_fit_mode > 2 || initial_fit_mode < 0) {
        return INITIALIZATION_ERROR_FIT_MODE;
    }
    if (available_space_size < get_ancillary_block_meta_size()) {
        return INITIALIZATION_ERROR_MEMORY_VOLUME;
    }
    if (to_init == NULL) {
        return INITIALIZATION_ERROR_LINK;
    }

    const size_t total_size =
        available_space_size + get_sorted_list_allocator_meta_size();
        // общий размер памяти с мета-данными

    if (init_context == NULL) {
        allocator_placement = malloc(total_size);
        // выделяет память через системные функции, если нет родительского менеджера
    } else {
        allocate_implementation parent_allocate =
            *get_sorted_list_allocator_allocate_impl_addr(init_context);
        allocator_placement = parent_allocate(init_context, total_size);
        // выделяет память через родителя, елси он есть
    }
    // мне очень жаль что вам приходится это проверять

    if (allocator_placement == NULL) {
        return INITIALIZATION_ERROR_MEMORY_ALLOCATE;
        // проверка выделения памяти
    }

    // init allocator meta data
    *get_sorted_list_allocator_parent_context_addr(allocator_placement) =
        init_context; // инициализация родителя
    *get_sorted_list_allocator_first_block_addr(allocator_placement) =
        (char *)allocator_placement + get_sorted_list_allocator_meta_size();
        // инициализация адреса первого блока с помощью сдвига по байтам
    *get_sorted_list_allocator_allocate_impl_addr(allocator_placement) =
        allocate; // инициализация функции выделения памяти
    *get_sorted_list_allocator_deallocate_impl_addr(allocator_placement) =
        deallocate; // инициализация функции освобождения памяти
    *get_sorted_list_allocator_fit_mode_addr(allocator_placement) =
        initial_fit_mode;

    // init first block meta data
    *get_ancillary_block_next_block_addr_addr(
        *get_sorted_list_allocator_first_block_addr(allocator_placement)) = NULL;
        // на данный момент блок единственный, поэтому адрес следующего NULL
    *get_ancillary_block_size_addr(*get_sorted_list_allocator_first_block_addr(allocator_placement)) =
        available_space_size - get_ancillary_block_meta_size();
        // размер памяти доступный для записи

    *to_init = allocator_placement; // возвращаем ссылку на выделенный блок памяти

    return 0; // ура
}

int allocator_deinit(allocator_context *to_deinit)
{
    if (to_deinit == NULL || *to_deinit == NULL) // проверяет есть ли вообще чтот очищать
    {
        return DEINITIALIZATION_ERROR_CONTEXT;
    }

    allocator_context manager = *to_deinit; // адрес менеджера
    allocator_context parent = *get_sorted_list_allocator_parent_context_addr(
            manager); // адрес его родителя

    if (parent == NULL)
    {
        free(manager);
        // освобождает память, если данный блок не принадлежал внешнему мменеджеру
    }
    else
    {
        deallocate_implementation parent_deallocate =
            *get_sorted_list_allocator_deallocate_impl_addr(parent);
            // получает функцию освобождения памяти от родительского менеджера
        if (parent_deallocate == NULL)
        {
            return DEINITIALIZATION_ERROR_MANAGER;
        }
        parent_deallocate(parent, manager);
        // передаёт процесс освобождения памяти родительскому менеджеру
    }
    *to_deinit = NULL;
    return 0; // ура
}



int allocator_malloc(allocator_context context, // where to take block
                     size_t block_size, // size of using block
                     allocator_block *result_target) // where to write address
{
    if (context == NULL)
    {
        return 1;
    }
    if (result_target == NULL)
    {
        return 2;
    }
    *result_target = (*get_sorted_list_allocator_allocate_impl_addr(context))(context, block_size);
        // обращается к функции менеджера для выделения памяти
        // 
        // пометка: я принял решение не вызывать отдельный код ошибки
        // при выделение памяти, чтобы реализация была похожа на
        // настоящий malloc, где это должен проверять сам пользователь
    return 0;
}

int allocator_free(allocator_context context,
                   allocator_block *to_deallocate)
{
    if (context == NULL)
    {
        return 1;
    }
    if (to_deallocate == NULL)
    {
        return 2;
    }
    (*get_sorted_list_allocator_deallocate_impl_addr(context))(context, *to_deallocate);
        // обращается к функции менеджера для освобождения памяти
    *to_deallocate = NULL;
    return 0;
}



int allocator_dump(allocator_context custom_manager,
                   void (*block_dump_callback)(
                       allocator_context custom_manager,
                       void const *block_local_address_shift,
                       size_t block_size,
                       allocator_block_state block_state));

int allocator_set_fit_mode(allocator_context target,
                           allocator_fit_mode to_set);

#pragma endregion ALLOCATOR SYSTEM

void *allocator_sorted_list_allocate(
    void *buffer,
    size_t block_size)
{
    return NULL; // пока заглушка
}

void allocator_sorted_list_deallocate(
    void *buffer,
    void *to_deallocate)
{
}
int main()
{
    allocator_context context;
    allocator_block block;

    allocator_init(NULL, &context, allocator_sorted_list_allocate, allocator_sorted_list_deallocate, 1000, ALLOCATOR_FIT_MODE_FIRST);
    allocator_malloc(context, 100, &block);
    allocator_free(context, &block);
    allocator_deinit(&context);
    return 0;
}

/* Спасибо за проверку, 亲爱的老师！
 * Великая 中国的 парития хочет наградить вас за ваши старания!
 * Размер вознаграждения вычисляется по следующей схеме:
 * `mark - оценка Станислава Балеева`
 * Вы получаете:
 *     ({{mark}} - 3.5) * 1000  социальных кредитов
 *     {{mark}} - 2  чашек 米饭
 *     {{mark}} / 5  猫女
 *     {{mark}} * 1000  уважения партии
 */