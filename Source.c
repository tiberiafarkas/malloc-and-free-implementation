#include <stdio.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#include <stdlib.h>

int META_SIZE;
#define allign4(x) ((x + 3) & ~0x3);
#define HEAP_SIZE (1024 * 1024)

typedef struct heap_info* heap_ptr;
typedef enum { false, true } bool;

static void* Heap[HEAP_SIZE];
static size_t heapOffset = 0;

struct heap_info {
    bool free;
    size_t size;
    heap_ptr next, prev;
    void* ptr;
    char data[]; //points to where user data begins and is returned by the malloc \
        //=there is a variable length array of bytes that s beginning right here \
        //=points to the first byte of memory available for use after its metadata


        // [meta block | user data ....]   = (char*) block + offset_of_data_field
        // ^             ^
        // |             |
        // block         block->data
};

void* dll;

//using the first fit method, we are looking for the first block in the memory where our requested space can fit and return a pointer to that address
heap_ptr findSuitableBlock(heap_ptr* last, size_t requestedSize) { //last - a pointer to a pointer such that inside the function the actual value \
        //of the initial pointer can be changed
    heap_ptr head = dll;

    while (head && ( head->free == false || head->size < requestedSize ) ) {
        *last = head;
        head = head->next;
    }

    //if found head points to a suitable block
    //else it returns null
    return head;
}


//when we are allocating a block for a memory request, its space might be bigger than our requested space, \
//so we could split it in two - an allocated block of size = requested size and the remained free space
void splitSpace(heap_ptr block, size_t requestedSize) {
    heap_ptr new_block;
    new_block = (heap_ptr)(block->data + requestedSize);
    new_block->size = block->size - requestedSize - META_SIZE;
    new_block->next = block->next;
    new_block->free = true;
    new_block->ptr = new_block->data;
    new_block->prev = block;
    block->next = new_block;
    block->size = requestedSize;

    if (new_block->next)
        new_block->next->prev = new_block;
}

//when the already available blocks of memory is not suitable or if no block exist already \
//the next block of memory will be added in the linked list
heap_ptr extendHeap(heap_ptr last, size_t requestedSize) {
    if (heapOffset + META_SIZE + requestedSize > HEAP_SIZE)
        return NULL; //no more suitable memory

    heap_ptr block = (heap_ptr)Heap + heapOffset;
    heapOffset += META_SIZE + requestedSize;
    //printf("%ld changed heapOffset \n", heapOffset);
    block->size = requestedSize;
    block->free = false;
    block->next = NULL;
    block->prev = last;
    block->ptr = block->data;

    if (last != NULL) {
        last->next = block;
    }

    return block;
}

void* Malloc(size_t size) {
    heap_ptr block, last;
    size_t requestedSize = allign4(size);

    if (dll == NULL) {
        block = extendHeap(NULL, requestedSize);
        if (block == NULL) {
            return NULL;
        }
        dll = block;
    }
    else {
        last = dll;
        block = findSuitableBlock(&last, requestedSize);
        if (block != NULL) {
            if (block->size - requestedSize - META_SIZE >= 4) { //we dont care if the remaining space is < 4 because we can t use it most of the time
                splitSpace(block, requestedSize);
            }
            block->free = false;
        }
        else {
            block = extendHeap(last, requestedSize);
            if (block == NULL)
                return NULL;
        }
    }
    printf("%ld\n", heapOffset);
    return block->data;
}

heap_ptr merge_blocks(heap_ptr block) {
    if (block->next && block->next->free == true) {
        block->size += META_SIZE + block->next->size;
        block->next = block->next->next;
    }

    if (block->next)
        block->next->prev = block;

    if (block->prev && block->prev->free == true) {
        block->prev->size += META_SIZE + block->size;
        block->prev->next = block->next;
        if (block->next)
            block->next->prev = block->prev;
        block = block->prev;
    }

    return block;
}

heap_ptr getBlockAddress(void* p) {
    char* tmp = p;
    tmp -= META_SIZE;
    p = tmp;
    return (heap_ptr)p;
}


//checks if the given pointer address is indeed created by invoking malloc
int isAddressValid(void* p) {
    if (dll == NULL) return 0;

    if (p > (void*)Heap && p < (void*)(Heap + heapOffset))
        return p == getBlockAddress(p)->ptr;

    return 0;
}

void Free(void* ptr) {
    if (!isAddressValid(ptr)) return;

    heap_ptr block = getBlockAddress(ptr);
    block->free = true;
    block = merge_blocks(block);

    // Only shrink heapOffset if the freed block is at the top of the heap
    if (block->next == NULL)
        heapOffset = ((char*)block - (char*)Heap) / sizeof(void*);

    //In C, pointer arithmetic on void* is not standard. GCC allows it as an extension, but the compiler treats it as pointer arithmetic with size 1 byte in some compilers, undefined in others. \
//  That’s why we cast to(char*) : a char* has size 1, so pointer subtraction now gives you exactly the number of bytes between the two addresses.
}

int main() {
    META_SIZE = sizeof(struct heap_info);
    int* arr = Malloc(sizeof(int) * 10);
    printf("%p\n", (void*)arr);
    arr[4] = 5;
    printf("%p\n", (void*)(arr + 5));
    printf("%d\n", arr[4]);
    int* arr2 = Malloc(sizeof(int) * 10);
    printf("%p\n", (void*)arr2);
    int* a = Malloc(sizeof(int) * 10);
    printf("%p\n", (void*)a);
    //char* ch = Malloc(sizeof(char) * 256);
    //printf("%d", *ch);
    Free(arr);
    int* arr1 = Malloc(sizeof(int) * 10);
    printf("%p\n", (void*)arr1);
    /*int* arr3 = malloc(sizeof(int) * 10);
    printf("%p\n", (void*)arr3);*/
    return 0;
}
