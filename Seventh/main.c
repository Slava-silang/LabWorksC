//
// Created by slava on 07.12.2026.
//
#include "allocator.h"
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned long id;
    char name[11];
    char surname[16];
    int day, month, year;
} Person;

typedef struct Node {
    Person person;
    struct Node *next;
} Node;

typedef struct {
    Node *head;
    allocator_context manager;
} PersonList;

/* Earlier birthday means greater age in days on the same current date. */
static int birthday_compare(const Person *a, const Person *b)
{
    if (a->year != b->year) return a->year < b->year ? -1 : 1;
    if (a->month != b->month) return a->month < b->month ? -1 : 1;
    return (a->day > b->day) - (a->day < b->day);
}

static int list_add(PersonList *list, const Person *person)
{
    allocator_block memory = NULL;
    if (allocator_malloc(list->manager, sizeof(Node), &memory) != 0 || !memory)
        return 1;
    Node *node = memory;
    node->person = *person;
    Node **position = &list->head;
    /* Preserve input order for equal birthdays. */
    while (*position && birthday_compare(&(*position)->person, person) <= 0)
        position = &(*position)->next;
    node->next = *position;
    *position = node;
    return 0;
}

static int list_remove(PersonList *list, unsigned long id)
{
    Node **position = &list->head;
    while (*position) {
        Node *node = *position;
        if (node->person.id != id) {
            position = &node->next;
            continue;
        }
        Node *next = node->next;
        allocator_block memory = node;
        if (allocator_free(list->manager, &memory) != 0) return 1;
        *position = next;
    }
    return 0;
}

static int list_clear(PersonList *list)
{
    while (list->head) {
        Node *next = list->head->next;
        allocator_block memory = list->head;
        if (allocator_free(list->manager, &memory) != 0) return 1;
        list->head = next;
    }
    return 0;
}

static void list_print(const PersonList *list)
{
    for (const Node *node = list->head; node; node = node->next) {
        const Person *p = &node->person;
        printf("%lu %s %s %02d.%02d.%04d\n", p->id, p->name,
               p->surname, p->day, p->month, p->year);
    }
}

static int process_commands(PersonList *list, FILE *file)
{
    char line[512];
    size_t number = 0;
    while (fgets(line, sizeof(line), file)) {
        ++number;
        char command[16];
        int consumed = 0;
        if (sscanf(line, "%15s%n", command, &consumed) != 1) continue;
        if (strcmp(command, "add") == 0) {
            Person p = {0};
            /* Whitespace around date separators is accepted. */
            if (sscanf(line + consumed, "%lu %10s %15s %d . %d . %d",
                       &p.id, p.name, p.surname,
                       &p.day, &p.month, &p.year) != 6) goto invalid;
            if (list_add(list, &p) != 0) {
                fprintf(stderr, "Not enough memory on line %zu.\n", number);
                return 1;
            }
        } else if (strcmp(command, "remove") == 0) {
            unsigned long id;
            if (sscanf(line + consumed, "%lu", &id) != 1) goto invalid;
            if (list_remove(list, id) != 0) return 1;
        } else {
            goto invalid;
        }
        continue;
invalid:
        fprintf(stderr, "Invalid command on line %zu.\n", number);
        return 1;
    }
    return ferror(file) ? 1 : 0;
}

static void dump_block(allocator_context manager, const void *offset,
                       size_t size, allocator_block_state state)
{
    (void)manager;
    (void)state;
    printf("[0x%" PRIxPTR "|%zu]\n", (uintptr_t)offset, size);
}

static int is_prime(int n)
{
    for (int divisor = 2; divisor <= n / divisor; ++divisor)
        if (n % divisor == 0) return 0;
    return n >= 2;
}

static int parse_arguments(int argc, char **argv, size_t *size,
                           allocator_fit_mode *mode)
{
    if (argc != 4 || argv[1][0] < '0' || argv[1][0] > '9') return 1;
    errno = 0;
    char *end;
    uintmax_t value = strtoumax(argv[1], &end, 10);
    if (errno || *end || value == 0 || value > SIZE_MAX) return 1;
    *size = (size_t)value;
    if (strcmp(argv[2], "first") == 0 || strcmp(argv[2], "0") == 0)
        *mode = ALLOCATOR_FIT_MODE_FIRST;
    else if (strcmp(argv[2], "best") == 0 || strcmp(argv[2], "1") == 0)
        *mode = ALLOCATOR_FIT_MODE_BEST;
    else if (strcmp(argv[2], "worst") == 0 || strcmp(argv[2], "2") == 0)
        *mode = ALLOCATOR_FIT_MODE_WORST;
    else return 1;
    return 0;
}

int main(int argc, char **argv)
{
    size_t size;
    allocator_fit_mode mode;
    if (parse_arguments(argc, argv, &size, &mode) != 0) {
        fprintf(stderr, "Usage: %s <bytes> <first|best|worst> <commands.txt>\n", argv[0]);
        return EXIT_FAILURE;
    }
    FILE *file = fopen(argv[3], "r");
    if (!file) { perror(argv[3]); return EXIT_FAILURE; }
    allocator_context manager = NULL;
    int error = allocator_init(NULL, &manager,
                              allocator_sorted_list_allocate,
                              allocator_sorted_list_deallocate, size, mode);
    if (error != 0 || !manager) {
        fprintf(stderr, "Allocator initialization failed: %d\n", error);
        fclose(file);
        return EXIT_FAILURE;
    }
    PersonList list = {NULL, manager};
    allocator_block string_memory = NULL;
    allocator_block primes_memory = NULL;
    int result = EXIT_FAILURE;
    const char message[] = "It works!";
    if (allocator_malloc(manager, sizeof(message), &string_memory) != 0 ||
        !string_memory) goto cleanup;
    memcpy(string_memory, message, sizeof(message));
    if (allocator_malloc(manager, 25 * sizeof(int), &primes_memory) != 0 ||
        !primes_memory) goto cleanup;
    int *primes = primes_memory;
    for (int candidate = 2, count = 0; count < 25; ++candidate)
        if (is_prime(candidate)) primes[count++] = candidate;
    if (process_commands(&list, file) != 0) goto cleanup;
    puts((const char *)string_memory);
    for (int i = 0; i < 25; ++i) printf("%d%c", primes[i], i == 24 ? '\n' : ' ');
    puts("People (oldest first):");
    list_print(&list);
    puts("Memory blocks:");
    if (allocator_dump(manager, dump_block) != 0) goto cleanup;
    result = EXIT_SUCCESS;
cleanup:
    if (result != EXIT_SUCCESS) fputs("Operation failed; cleaning up.\n", stderr);
    if (fclose(file) != 0) result = EXIT_FAILURE;
    if (list_clear(&list) != 0) result = EXIT_FAILURE;
    if (primes_memory && allocator_free(manager, &primes_memory) != 0)
        result = EXIT_FAILURE;
    if (string_memory && allocator_free(manager, &string_memory) != 0)
        result = EXIT_FAILURE;
    if (allocator_deinit(&manager) != 0) result = EXIT_FAILURE;
    return result;
}
