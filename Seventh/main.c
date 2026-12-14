//
// Created by slava on 07.12.2026.
//
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <errno.h>
#include <ctype.h>
#include "allocator.h"


typedef struct person {
    unsigned long id;
    char name[11];
    char surname[16];
    int day;
    int month;
    int year;
} person;

typedef struct list_node {
    person data;
    struct list_node *next_node;
} list_node;

typedef struct linked_list {
    list_node *first_node;
    allocator_context context;
} linked_list;

// Чем раньше человек родился, тем он старше
static int is_older(person *first, person *second)
{
    if (first->year != second->year) {
        return first->year < second->year;
    }
    if (first->month != second->month) {
        return first->month < second->month;
    }
    return first->day < second->day;
}

static int add_person(linked_list *list, person data)
{
    allocator_block block = NULL;
    if (allocator_malloc(list->context, sizeof(list_node), &block) != 0 || block == NULL) {
        return 1;
    }

    list_node *new_node = block;
    new_node->data = data;

    list_node *previous_node = NULL;
    list_node *current_node = list->first_node;

    // Пропускаем всех, кто старше или родился в тот же день
    while (current_node != NULL) {
        if (is_older(&data, &current_node->data)) {
            break;
        }
        previous_node = current_node;
        current_node = current_node->next_node;
    }

    new_node->next_node = current_node;
    if (previous_node == NULL) {
        list->first_node = new_node;
    } else {
        previous_node->next_node = new_node;
    }
    return 0;
}

static int remove_person(linked_list *list, unsigned long id)
{
    list_node *previous_node = NULL;
    list_node *current_node = list->first_node;

    while (current_node != NULL) {
        if (current_node->data.id == id) {
            // После освобождения обращаться к полям элемента уже нельзя
            list_node *next_node = current_node->next_node;
            allocator_block block = current_node;
            if (allocator_free(list->context, &block) != 0) {
                return 1;
            }

            if (previous_node == NULL) {
                list->first_node = next_node;
            } else {
                previous_node->next_node = next_node;
            }
            // Следующий элемент может иметь такой же id
            current_node = next_node;
        } else {
            previous_node = current_node;
            current_node = current_node->next_node;
        }
    }
    return 0;
}

static int free_list(linked_list *list)
{
    while (list->first_node != NULL) {
        list_node *next_node = list->first_node->next_node;
        allocator_block block = list->first_node;
        if (allocator_free(list->context, &block) != 0) {
            return 1;
        }
        list->first_node = next_node;
    }
    return 0;
}

static void print_list(linked_list *list)
{
    list_node *current_node = list->first_node;
    while (current_node != NULL) {
        person data = current_node->data;
        printf("%lu %s %s %02d.%02d.%04d\n", data.id, data.name,
               data.surname, data.day, data.month, data.year);
        current_node = current_node->next_node;
    }
}

static int read_id(const char *text, char **end, unsigned long *id)
{
    while (isspace((unsigned char)*text)) {
        text++;
    }
    if (!isdigit((unsigned char)*text)) {
        return 1;
    }

    errno = 0;
    *id = strtoul(text, end, 10);
    if (errno == ERANGE || (**end != '\0' && !isspace((unsigned char)**end))) {
        return 1;
    }
    return 0;
}

static int read_file(FILE *file, linked_list *list)
{
    char line[512];
    char command[16];
    size_t line_number = 0;

    // Считываем команды построчно, чтобы при ошибке вывести номер строки
    while (fgets(line, sizeof(line), file) != NULL) {
        line_number++;
        if (strchr(line, '\n') == NULL && !feof(file)) {
            fprintf(stderr, "Line %zu is too long.\n", line_number);
            return 1;
        }

        int command_end = 0;
        if (sscanf(line, "%15s%n", command, &command_end) != 1) {
            continue;
        }

        char *after_id = NULL;
        if (strcmp(command, "add") == 0) {
            person data = {0};
            int name_end = 0, surname_end = 0, date_end = 0;
            if (read_id(line + command_end, &after_id, &data.id) != 0
                || sscanf(after_id, " %10s%n %15s%n %2d . %2d . %4d %n",
                          data.name, &name_end, data.surname, &surname_end,
                          &data.day, &data.month, &data.year, &date_end) != 5
                || !isspace((unsigned char)after_id[name_end])
                || !isspace((unsigned char)after_id[surname_end])
                || after_id[date_end] != '\0') {
                fprintf(stderr, "Invalid command on line %zu.\n", line_number);
                return 1;
            }
            if (add_person(list, data) != 0) {
                fprintf(stderr, "Not enough memory on line %zu.\n", line_number);
                return 1;
            }
        } else if (strcmp(command, "remove") == 0) {
            unsigned long id;
            if (read_id(line + command_end, &after_id, &id) != 0
                || after_id[strspn(after_id, " \t\r\n\v\f")] != '\0') {
                fprintf(stderr, "Invalid command on line %zu.\n", line_number);
                return 1;
            }
            if (remove_person(list, id) != 0) {
                return 1;
            }
        } else {
            fprintf(stderr, "Invalid command on line %zu.\n", line_number);
            return 1;
        }
    }
    return ferror(file) != 0;
}

static void block_dump_callback(allocator_context custom_manager,
                                void const *block_local_address_shift,
                                size_t block_size,
                                allocator_block_state block_state)
{
    (void)custom_manager;
    (void)block_state;
    printf("[0x%" PRIxPTR "|%zu]\n", (uintptr_t)block_local_address_shift, block_size);
}

static int is_prime(int number)
{
    for (int i = 2; i <= number / i; i++) {
        if (number % i == 0) {
            return 0;
        }
    }
    return number >= 2;
}

static int get_fit_mode(char *argument, allocator_fit_mode *fit_mode)
{
    if (strcmp(argument, "first") == 0 || strcmp(argument, "0") == 0) {
        *fit_mode = ALLOCATOR_FIT_MODE_FIRST;
    } else if (strcmp(argument, "best") == 0 || strcmp(argument, "1") == 0) {
        *fit_mode = ALLOCATOR_FIT_MODE_BEST;
    } else if (strcmp(argument, "worst") == 0 || strcmp(argument, "2") == 0) {
        *fit_mode = ALLOCATOR_FIT_MODE_WORST;
    } else {
        return 1;
    }
    return 0;
}

static int get_memory_size(char *argument, size_t *memory_size)
{
    if (argument[0] < '0' || argument[0] > '9') {
        return 1;
    }

    char *end = NULL;
    errno = 0;
    uintmax_t size = strtoumax(argument, &end, 10);
    if (errno != 0 || *end != '\0' || size == 0 || size > SIZE_MAX) {
        return 1;
    }
    *memory_size = (size_t)size;
    return 0;
}

static int run_program(FILE *file, linked_list *list,
                       allocator_block *string_block, allocator_block *array_block)
{
    // sizeof учитывает нуль-терминатор строки
    if (allocator_malloc(list->context, sizeof("It works!"), string_block) != 0
        || *string_block == NULL) {
        return 1;
    }
    char *string = *string_block;
    strcpy(string, "It works!");

    if (allocator_malloc(list->context, sizeof(int) * 25, array_block) != 0
        || *array_block == NULL) {
        return 1;
    }

    int *array = *array_block;
    int index = 0;
    int number = 2;
    while (index < 25) {
        if (is_prime(number)) {
            array[index] = number;
            index++;
        }
        number++;
    }

    if (read_file(file, list) != 0) {
        return 1;
    }

    printf("%s\n", string);
    for (int i = 0; i < 25; i++) {
        if (i != 0) {
            printf(" ");
        }
        printf("%d", array[i]);
    }
    printf("\nPeople (oldest first):\n");
    print_list(list);
    printf("Memory blocks:\n");
    return allocator_dump(list->context, block_dump_callback);
}

int main(int argc, char *argv[])
{
    size_t memory_size = 0;
    allocator_fit_mode fit_mode;
    if (argc != 4 || get_memory_size(argv[1], &memory_size) != 0
        || get_fit_mode(argv[2], &fit_mode) != 0) {
        fprintf(stderr, "Usage: %s <bytes> <first|best|worst> <commands.txt>\n", argv[0]);
        return 1;
    }

    FILE *file = fopen(argv[3], "r");
    if (file == NULL) {
        perror(argv[3]);
        return 1;
    }

    allocator_context context = NULL;
    int error = allocator_init(NULL, &context, allocator_sorted_list_allocate,
                               allocator_sorted_list_deallocate, memory_size, fit_mode);
    if (error != 0 || context == NULL) {
        fprintf(stderr, "Allocator initialization failed: %d\n", error);
        fclose(file);
        return 1;
    }

    linked_list list;
    list.first_node = NULL;
    list.context = context;
    allocator_block string_block = NULL;
    allocator_block array_block = NULL;

    error = run_program(file, &list, &string_block, &array_block);
    if (error != 0) {
        fprintf(stderr, "Operation failed; cleaning up.\n");
        error = 1;
    }

    // Даже при ошибке освобождаем все, что успели выделить
    if (fclose(file) != 0) {
        error = 1;
    }
    if (free_list(&list) != 0) {
        error = 1;
    }
    if (array_block != NULL && allocator_free(context, &array_block) != 0) {
        error = 1;
    }
    if (string_block != NULL && allocator_free(context, &string_block) != 0) {
        error = 1;
    }
    if (allocator_deinit(&context) != 0) {
        error = 1;
    }
    return error;
}
