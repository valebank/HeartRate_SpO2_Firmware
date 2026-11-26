// Routes C++ heap allocation through FreeRTOS pvPortMalloc/vPortFree.
// This keeps all dynamic allocation under FreeRTOS heap management and
// within the budget defined by configTOTAL_HEAP_SIZE in FreeRTOSConfig.h.
#include "FreeRTOS.h"
#include <stddef.h>

void *operator new(size_t size)
{
    return pvPortMalloc(size);
}

void *operator new[](size_t size)
{
    return pvPortMalloc(size);
}

void operator delete(void *ptr) noexcept
{
    vPortFree(ptr);
}

void operator delete[](void *ptr) noexcept
{
    vPortFree(ptr);
}

void operator delete(void *ptr, size_t) noexcept
{
    vPortFree(ptr);
}

void operator delete[](void *ptr, size_t) noexcept
{
    vPortFree(ptr);
}
