//
// Created by slava on 29.11.2026.
//

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define NO_INDEX -1

#pragma region INIT

typedef enum {
    MONDAY,
    TUESDAY,
    WEDNESDAY,
    THURSDAY,
    FRIDAY,
    SATURDAY,
    SUNDAY
} weekday;

typedef enum {
    SUNNY,
    RAIN,
    CLOUDY,
    COLD,
    WARM,
    SNOWY
} weather;

typedef struct element {
    weekday day;
    weather w;
    size_t next;
} element;

typedef struct list {
    size_t first;
    size_t last;
    size_t length;
    size_t capacity;
    element *buffer;
    size_t first_empty;
} list;

typedef struct iter {
    list *lst;
    size_t current;
} iter;

typedef enum {
    CREATION_MEMORY_ALLOCATION_ERROR = 11,
    INVALID_ELEMENT_ERROR = 12,
    NOT_FOUND_ELEMENT = 13
} errors;

#pragma endregion

int creat_list(list *lst) {
    if (lst == NULL) {
        return INVALID_ELEMENT_ERROR;
    }

    *lst = (list){
        .first = NO_INDEX,
        .last = NO_INDEX,
        .first_empty = NO_INDEX
    };

    size_t capacity = 4;
    element *buffer = malloc(capacity * sizeof(*buffer));

    if (buffer == NULL) {
        return CREATION_MEMORY_ALLOCATION_ERROR;
    }

    for (size_t i = 0; i + 1 < capacity; ++i) {
        buffer[i].next = i + 1;
    }

    buffer[capacity - 1].next = NO_INDEX;

    lst->buffer = buffer;
    lst->capacity = capacity;
    lst->first_empty = 0;

    return 0;
}


void destroy_list(list *lst) {
    if (lst == NULL) {
        return;
    }

    free(lst->buffer);

    *lst = (list){
        .first = NO_INDEX,
        .last = NO_INDEX,
        .first_empty = NO_INDEX
    };
}


static bool valid_value(const element *el) {
    return el != NULL &&
           el->day >= MONDAY && el->day <= SUNDAY &&
           el->w >= SUNNY && el->w <= SNOWY;
}


static bool find_previous(
    const list *lst,
    size_t index,
    size_t *previous
) {
    *previous = NO_INDEX;

    if (index == NO_INDEX || index >= lst->capacity) {
        return false;
    }

    size_t current = lst->first;

    while (current != NO_INDEX) {
        if (current == index) {
            return true;
        }

        *previous = current;
        current = lst->buffer[current].next;
    }

    return false;
}


static int grow_list(list *lst) {
    if (lst->buffer == NULL || lst->capacity == 0) {
        return INVALID_ELEMENT_ERROR;
    }

    size_t old_capacity = lst->capacity;

    if (old_capacity > SIZE_MAX / 2) {
        return CREATION_MEMORY_ALLOCATION_ERROR;
    }

    size_t new_capacity = old_capacity * 2;

    if (new_capacity > SIZE_MAX / sizeof(element)) {
        return CREATION_MEMORY_ALLOCATION_ERROR;
    }

    element *new_buffer = realloc(
        lst->buffer,
        new_capacity * sizeof(*new_buffer)
    );

    if (new_buffer == NULL) {
        return CREATION_MEMORY_ALLOCATION_ERROR;
    }

    lst->buffer = new_buffer;

    for (size_t i = old_capacity; i + 1 < new_capacity; ++i) {
        new_buffer[i].next = i + 1;
    }

    new_buffer[new_capacity - 1].next = lst->first_empty;

    lst->first_empty = old_capacity;
    lst->capacity = new_capacity;

    return 0;
}


static void unlink_element(
    list *lst,
    size_t index,
    size_t previous
) {
    size_t next = lst->buffer[index].next;

    if (previous == NO_INDEX) {
        lst->first = next;
    } else {
        lst->buffer[previous].next = next;
    }

    if (lst->last == index) {
        lst->last = previous;
    }

    lst->buffer[index].next = lst->first_empty;
    lst->first_empty = index;

    --lst->length;
}

bool is_empty(const list *lst) {
    return lst->length == 0;
}


size_t length(const list *lst) {
    return lst->length;
}


int append_element(list *lst, const element *el) {
    if (lst == NULL || !valid_value(el)) {
        return INVALID_ELEMENT_ERROR;
    }

    weekday day = el->day;
    weather w = el->w;

    if (lst->first_empty == NO_INDEX) {
        int error = grow_list(lst);

        if (error != 0) {
            return error;
        }
    }

    size_t index = lst->first_empty;
    lst->first_empty = lst->buffer[index].next;

    lst->buffer[index] = (element){
        .day = day,
        .w = w,
        .next = NO_INDEX
    };

    if (lst->last == NO_INDEX) {
        lst->first = index;
    } else {
        lst->buffer[lst->last].next = index;
    }

    lst->last = index;
    ++lst->length;

    return 0;
}


int remove_element(list *lst, size_t index) {
    if (lst == NULL || index == NO_INDEX ||
        index >= lst->capacity) {
        return INVALID_ELEMENT_ERROR;
    }

    size_t previous;

    if (!find_previous(lst, index, &previous)) {
        return NOT_FOUND_ELEMENT;
    }

    unlink_element(lst, index, previous);

    return 0;
}


void print_list(const list *lst) {
    if (lst == NULL) {
        return;
    }

    static const char *const days[] = {
        "Monday", "Tuesday", "Wednesday", "Thursday",
        "Friday", "Saturday", "Sunday"
    };

    static const char *const weathers[] = {
        "sunny", "rain", "cloudy", "cold", "warm", "snowy"
    };

    size_t current = lst->first;

    while (current != NO_INDEX) {
        const element *el = &lst->buffer[current];

        printf("%s: %s\n", days[el->day], weathers[el->w]);

        current = el->next;
    }
}


int search(const list *lst, weekday key, weather *result) {
    if (lst == NULL || result == NULL ||
        key < MONDAY || key > SUNDAY) {
        return INVALID_ELEMENT_ERROR;
    }

    size_t current = lst->first;

    while (current != NO_INDEX) {
        if (lst->buffer[current].day == key) {
            *result = lst->buffer[current].w;
            return 0;
        }

        current = lst->buffer[current].next;
    }

    return NOT_FOUND_ELEMENT;
}


int bubble_sort(list *lst) {
    if (lst == NULL) {
        return INVALID_ELEMENT_ERROR;
    }

    bool swapped = true;

    while (swapped) {
        swapped = false;

        size_t current = lst->first;

        while (current != NO_INDEX) {
            size_t next = lst->buffer[current].next;

            if (next == NO_INDEX) {
                break;
            }

            if (lst->buffer[current].w < lst->buffer[next].w) {
                weekday temp_day = lst->buffer[current].day;
                weather temp_w = lst->buffer[current].w;

                lst->buffer[current].day = lst->buffer[next].day;
                lst->buffer[current].w = lst->buffer[next].w;

                lst->buffer[next].day = temp_day;
                lst->buffer[next].w = temp_w;

                swapped = true;
            }

            current = next;
        }
    }

    return 0;
}




iter begin(list *lst) {
    return (iter){
        .lst = lst,
        .current = lst != NULL ? lst->first : NO_INDEX
    };
}


iter end(list *lst) {
    return (iter){
        .lst = lst,
        .current = NO_INDEX
    };
}


bool iter_equal(iter left, iter right) {
    return left.lst == right.lst &&
           left.current == right.current;
}


iter increment(iter it) {
    if (it.lst != NULL && it.current != NO_INDEX) {
        it.current = it.lst->buffer[it.current].next;
    }

    return it;
}


int add_element_before(iter *it, const element *el) {
    if (it == NULL || it->lst == NULL || !valid_value(el)) {
        return INVALID_ELEMENT_ERROR;
    }

    list *lst = it->lst;

    weekday day = el->day;
    weather w = el->w;

    size_t previous;

    if (it->current == NO_INDEX) {
        previous = lst->last;
    } else if (!find_previous(lst, it->current, &previous)) {
        return NOT_FOUND_ELEMENT;
    }

    if (lst->first_empty == NO_INDEX) {
        int error = grow_list(lst);

        if (error != 0) {
            return error;
        }
    }

    size_t index = lst->first_empty;
    lst->first_empty = lst->buffer[index].next;

    lst->buffer[index] = (element){
        .day = day,
        .w = w,
        .next = it->current
    };

    if (previous == NO_INDEX) {
        lst->first = index;
    } else {
        lst->buffer[previous].next = index;
    }

    if (it->current == NO_INDEX) {
        lst->last = index;
    }

    ++lst->length;
    it->current = index;

    return 0;
}


int remove_iter(iter *it) {
    if (it == NULL || it->lst == NULL ||
        it->current == NO_INDEX) {
        return INVALID_ELEMENT_ERROR;
    }

    size_t previous;

    if (!find_previous(it->lst, it->current, &previous)) {
        return NOT_FOUND_ELEMENT;
    }

    size_t next = it->lst->buffer[it->current].next;

    unlink_element(it->lst, it->current, previous);

    it->current = next;

    return 0;
}

int main(void) {
    list lst;

    int error = creat_list(&lst);

    if (error != 0) {
        printf("Ошибка создания списка: %d\n", error);
        return 1;
    }

    element elements[] = {
        {.day = MONDAY,    .w = SUNNY},
        {.day = TUESDAY,   .w = RAIN},
        {.day = WEDNESDAY, .w = CLOUDY},
        {.day = THURSDAY,  .w = COLD},
        {.day = FRIDAY,    .w = SNOWY}
    };

    size_t count = sizeof(elements) / sizeof(elements[0]);

    for (size_t i = 0; i < count; ++i) {
        error = append_element(&lst, &elements[i]);

        if (error != 0) {
            printf("Ошибка добавления: %d\n", error);
            destroy_list(&lst);
            return 1;
        }
    }

    print_list(&lst);
    printf("Количество элементов: %zu\n", length(&lst));

    for (iter it = begin(&lst); !iter_equal(it, end(&lst)); it = increment(it)) {
        printf("Элемент: %d\n", lst.buffer[it.current].day);
    }

    destroy_list(&lst);
    return 0;
}