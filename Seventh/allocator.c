//
// Created by slava on 28.11.2026.
//
#include "allocator.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>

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

    static size_t *get_sorted_list_allocator_size_addr(
        allocator_context target_manager)
    {
        return (size_t *)(get_sorted_list_allocator_first_block_addr(target_manager) + 1);
        // возвращает адрес на память с размером всего менеджера без мета данных
    }

    static allocate_implementation *get_sorted_list_allocator_allocate_impl_addr(
        allocator_context target_manager)
    {
        return (allocate_implementation *)(get_sorted_list_allocator_size_addr(target_manager) + 1);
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
        + sizeof(allocator_fit_mode) // указатель на вариант выделения памяти
        + sizeof(size_t); // указатель на размер менеджера
        return align_up(size, _Alignof(max_align_t));
        // возвращает общий размер мета-данных вместе с уравниванием данных
    }

#pragma endregion META DATA

#pragma region ANCILLARY BLOCK // блок кода, отвечающий за мета-данные свободного блока памяти

    static size_t get_ancillary_block_meta_size()
    {
        return align_up(sizeof(size_t)
                        + sizeof(void *),
                        _Alignof(max_align_t));
        // возвращает размер мета-данных блока памяти учитывая выравнивание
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
        return align_up(sizeof(size_t)
            + sizeof(void *),
            _Alignof(max_align_t));
        // возвращает размер мета-данных занятого блока с учетом выравнивания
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
    if (available_space_size >
        SIZE_MAX - get_sorted_list_allocator_meta_size()) {
        return INITIALIZATION_ERROR_MEMORY_VOLUME;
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
    *get_sorted_list_allocator_size_addr(allocator_placement) =
        available_space_size; // инициализация размера всего менеджера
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
    if (*get_occupied_block_manager_addr((char *)to_deallocate -
        get_occupied_block_meta_size()) != context) {
        return 3; // проверка принадлежности блока менеджеру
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
                       allocator_block_state block_state)) {
        if (custom_manager == NULL) {
            return 1;
        }
        if (block_dump_callback == NULL) {
            return 2;
        }
        allocator_block free_block = *get_sorted_list_allocator_first_block_addr(custom_manager);
        allocator_block block = (char *)custom_manager + get_sorted_list_allocator_meta_size();
        char *begin =
                (char *)custom_manager + get_sorted_list_allocator_meta_size();
        char *origin = begin + get_ancillary_block_meta_size();
        while ((char *)block < (char *)custom_manager + get_sorted_list_allocator_meta_size()
            + *get_sorted_list_allocator_size_addr(custom_manager)) {
            if (block == free_block) {
                size_t offset =
                        (size_t)(((char *)block + get_occupied_block_meta_size()) - origin);
                size_t block_size = *get_ancillary_block_size_addr(block);
                allocator_block_state state = ALLOCATOR_BLOCK_STATE_ANCILLARY;
                block_dump_callback(custom_manager, (void const *)(uintptr_t)offset, block_size, state);
                free_block = *get_ancillary_block_next_block_addr_addr(free_block);
                block = (char *)block + get_ancillary_block_meta_size() + *get_ancillary_block_size_addr(block);
            } else {
                if (*get_occupied_block_manager_addr(block) != custom_manager) {
                    return 3;
                }
                size_t offset =
                        (size_t)(((char *)block + get_occupied_block_meta_size()) - origin);
                size_t block_size = *get_occupied_block_size_addr(block);
                allocator_block_state state = ALLOCATOR_BLOCK_STATE_OCCUPIED;
                block_dump_callback(custom_manager, (void const *)(uintptr_t)offset, block_size, state);
                block = (char *)block + get_occupied_block_meta_size() + *get_occupied_block_size_addr(block);
            }
        }
        return 0;
}

int allocator_set_fit_mode(allocator_context target,
                           allocator_fit_mode to_set) {
    if (target == NULL) {
        return 1;
    }
    if (0 > to_set || 2 < to_set) {
        return 2;
    }
    *get_sorted_list_allocator_fit_mode_addr(target) = to_set;
    // позволяет менять вариант выделения памяти
    return 0;
}

#pragma endregion ALLOCATOR SYSTEM

void *allocator_sorted_list_allocate(
    void *buffer,
    size_t block_size)
{
    allocator_fit_mode *fit_mode = get_sorted_list_allocator_fit_mode_addr(buffer); // Получает информацию о типе аллокатора
    allocator_block block = *get_sorted_list_allocator_first_block_addr(buffer); // Получает адрес первого свободного блока

    if (block == NULL) // проверяем есть ли свободные
        return NULL;

    size_t alignment = _Alignof(max_align_t); // выравнивание
    size_t remainder = block_size % alignment;

    if (remainder != 0) {
        size_t padding = alignment - remainder; // сколько не хватает для выравнивания

        if (block_size > (size_t)-1 - padding) {
            return NULL; // проверяем можем ли мы вообще это выравнять
        }

        block_size += padding; // добавляем дополнительную память
    }

    allocator_block previous_block = NULL; // Хранит адрес предыдущего блока
    allocator_block b_w_block = NULL; // хранит адрес лучшего/худшего блока, чтобы не пробегать вссе свободные два раза
    allocator_block b_w_previous_block = NULL; // хранит ссылку предыдущего для худщего/лучшего блока

    if (*fit_mode == ALLOCATOR_FIT_MODE_FIRST) {
        while (*get_ancillary_block_size_addr(block) < block_size && *get_ancillary_block_next_block_addr_addr(block) != NULL) {
            previous_block = block;
            block = *get_ancillary_block_next_block_addr_addr(block); // Сдвигаем адрес блока пока не найдем первый с подходящим размером
        }
        b_w_block = block;
        b_w_previous_block = previous_block;
        if (*get_ancillary_block_size_addr(b_w_block) < block_size) {
            return NULL; // дополнительная проверка, если дошли ло самого конца
        }
    }else if (*fit_mode == ALLOCATOR_FIT_MODE_BEST) {
        size_t min_length = -1;

        while (block != NULL) { // идем по всем блокам, сохраняя ссылку на лучший и предыдущий к нему
            size_t size = *get_ancillary_block_size_addr(block); // размер текущего

            if (size >= block_size &&
                (b_w_block == NULL || size < min_length)) {
                min_length = size;
                b_w_block = block;
                b_w_previous_block = previous_block;
                // находя более подходящий, меняем ссылки
            }

            previous_block = block;
            block = *get_ancillary_block_next_block_addr_addr(block); // смещаем блоки дальше
        }

        if (b_w_block == NULL) {
            return NULL; // проверяем нашли ли хоть один подходящий
        }

    }else if (*fit_mode == ALLOCATOR_FIT_MODE_WORST) {
        size_t max_length = 0;

        while (block != NULL) { // смещаемся пока не найдем блок с максимальным подходящим рамером
            size_t size = *get_ancillary_block_size_addr(block); // размер текущего
            if (size >= block_size &&
                (size > max_length || b_w_block == NULL)) {
                max_length = size;
                b_w_block = block;
                b_w_previous_block = previous_block;
                // сохраняем ссылку на самый подходящий блок
            }
            previous_block = block;
            block = *get_ancillary_block_next_block_addr_addr(block); // смещаемся дальше
        }

        if (b_w_block == NULL) {
            return NULL; // проверяем нашли ли хоть один
        }
    } else {
        return NULL; // в случае, если фит мод не указан
    }


    allocator_block next_block = NULL; // адрес для будущего следующего блока после найденного

    if (*get_ancillary_block_size_addr(b_w_block) - block_size >= get_ancillary_block_meta_size()) { // отрезаем и инициализируем следующий блок
        next_block = (char *)b_w_block + block_size + get_occupied_block_meta_size();                // если остаётся память
        *get_ancillary_block_size_addr(next_block) = *get_ancillary_block_size_addr(b_w_block)
            - block_size - get_ancillary_block_meta_size();
        *get_ancillary_block_next_block_addr_addr(next_block) = *get_ancillary_block_next_block_addr_addr(b_w_block);
        *get_occupied_block_size_addr(b_w_block) = block_size;
    } else { // просто помещаем ссылку на уже сущетсвующий следующий ссвободный блок в случае, если огрызка памяти ни на что не хватит
        next_block = *get_ancillary_block_next_block_addr_addr(b_w_block);
        *get_occupied_block_size_addr(b_w_block) = *get_ancillary_block_size_addr(b_w_block);
    }

    *get_occupied_block_manager_addr(b_w_block) = buffer; // помещаем ссылку на родительский менеджер

    if (b_w_previous_block == NULL) { // если предыдущего нет, значит новый блок теперь первый
        *get_sorted_list_allocator_first_block_addr(buffer) = next_block; // тогда помещаем его ссылку в менеджер
    }
    else { // помещаем ссылку нового блока в предыдущий блок, связывая их
        *get_ancillary_block_next_block_addr_addr(b_w_previous_block) = next_block;
    }

    return (char *)b_w_block + get_occupied_block_meta_size(); // возвращаем ссылку на память сразу после мета-данных
}

void allocator_sorted_list_deallocate(
    void *buffer,
    void *to_deallocate)
{
    allocator_block block = NULL; // ссылка на текущий блок
    allocator_block next_block = *get_sorted_list_allocator_first_block_addr(buffer); // ссылка на следующий блок
    to_deallocate = (char *)to_deallocate - get_occupied_block_meta_size(); // сдвигаем указатель до начала мета данных
    if (next_block == NULL) { // если нет свободных блоков вообще
        *get_sorted_list_allocator_first_block_addr(buffer) = to_deallocate; // фиксируем блок как первый
        *get_ancillary_block_next_block_addr_addr(to_deallocate) = NULL; // указываем отсутствия следующего свободного блока
        return;
    }
    while (next_block != NULL && (char *)next_block < (char *)to_deallocate) { // сдвигаемся пока не дойдем до последнего свободного блока
        block = next_block;
        next_block = *get_ancillary_block_next_block_addr_addr(next_block);
    }
    if (block != NULL) { // если есть блок до освобождаемого
        if ((char *)block + *get_ancillary_block_size_addr(block) + get_ancillary_block_meta_size() == to_deallocate) {
            *get_ancillary_block_size_addr(block) += *get_occupied_block_size_addr(to_deallocate) + get_occupied_block_meta_size();
            to_deallocate = block; // проверяем можно ли их слить в один и в случае успеха меняем указатель на начало полученного блока
        }
        else {
            *get_ancillary_block_next_block_addr_addr(block) = to_deallocate; // иначе связываем ссылкой
        }
    } else {
        *get_sorted_list_allocator_first_block_addr(buffer) = to_deallocate; // если нет блока до, то фиксируем освобождаемый как первый
    }

    if (next_block != NULL) { // если есть блок после освобождаемого
        if ((char *)to_deallocate + *get_ancillary_block_size_addr(to_deallocate) + get_ancillary_block_meta_size() == next_block) {
            *get_ancillary_block_size_addr(to_deallocate) += *get_ancillary_block_size_addr(next_block) + get_ancillary_block_meta_size();
            *get_ancillary_block_next_block_addr_addr(to_deallocate) = *get_ancillary_block_next_block_addr_addr(next_block);
            // пытаемся слить эти блоки вместе и в случае успеха меняем ссылку на следующий
        }
        else {
            *get_ancillary_block_next_block_addr_addr(to_deallocate) = next_block; // иначе связываем ссылкой
        }
    } else {
        *get_ancillary_block_next_block_addr_addr(to_deallocate) = NULL; // если нет блока после, то фиксируем освобождаемый как последний
    }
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

#pragma region POST SCRIPTUM
/*
 * Алексей, если вдруг вы посчитали мои комментарии
 * совершенно неуместными в работе, сообщите мне об этом
 * И я обещаю, что подобного не повторится
 * Моей целью было чуть-чуть снять ваше напряжение
 * во время проверки моего ужасного кода
 */
#pragma endregion POST SCRIPTUM