/**
 * Property Area Management Test
 * 
 * Tests for prop_area memory management functionality
 */

#include "system_properties.h"
#include "prop_area.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

static void test_prop_area_create(void) {
    printf("Testing prop_area creation...\n");
    
    struct prop_area* pa = prop_area_create(NULL, PA_SIZE_DEFAULT);
    assert(pa != NULL);
    assert(pa->magic_ == PROP_AREA_MAGIC);
    assert(pa->version_ == PROP_AREA_VERSION);
    
    printf("✓ prop_area creation test passed\n");
}

static void test_object_allocation(void) {
    printf("Testing object allocation...\n");
    
    struct prop_area* pa = prop_area_create(NULL, PA_SIZE_DEFAULT);
    assert(pa != NULL);
    
    // Test allocating objects of different sizes
    uint32_t offset1, offset2, offset3;
    void* obj1 = prop_area_allocate_obj(pa, 32, &offset1);
    void* obj2 = prop_area_allocate_obj(pa, 64, &offset2);
    void* obj3 = prop_area_allocate_obj(pa, 128, &offset3);
    
    assert(obj1 != NULL);
    assert(obj2 != NULL);
    assert(obj3 != NULL);
    
    // Offsets should be different and properly aligned
    assert(offset1 != offset2);
    assert(offset2 != offset3);
    assert(offset1 % 4 == 0);  // 4-byte aligned
    assert(offset2 % 4 == 0);
    assert(offset3 % 4 == 0);
    
    printf("✓ Object allocation test passed\n");
}

static void test_memory_bounds(void) {
    printf("Testing memory bounds...\n");
    
    struct prop_area* pa = prop_area_create(NULL, 1024); // Small area
    assert(pa != NULL);
    
    // Try to allocate more than available
    uint32_t offset;
    void* obj = prop_area_allocate_obj(pa, 2048, &offset); // Too large
    assert(obj == NULL); // Should fail
    
    printf("✓ Memory bounds test passed\n");
}

int main(void) {
    printf("=== Property Area Management Tests ===\n");
    
    test_prop_area_create();
    test_object_allocation();
    test_memory_bounds();
    
    printf("=== All prop_area tests passed! ===\n");
    return 0;
}
