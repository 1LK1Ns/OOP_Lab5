#include <gtest/gtest.h>
#include <cstddef>
#include <cstdint>
#include <memory_resource>
#include <string>
#include <vector>
#include "../include/memory_resource.h"
#include "../include/queue.h"

TEST(PmrQueueTest, PreservesFifoOrder) {
    CustomBlockMemoryResource resource(512);
    PmrQueue<int> queue(&resource);

    queue.push(1);
    queue.push(2);
    queue.push(3);

    EXPECT_EQ(queue.front(), 1);
    queue.pop();
    EXPECT_EQ(queue.front(), 2);
    queue.pop();
    EXPECT_EQ(queue.front(), 3);
    queue.pop();
    EXPECT_TRUE(queue.empty());
}

TEST(PmrQueueTest, IteratesOverElements) {
    CustomBlockMemoryResource resource(512);
    PmrQueue<int> queue(&resource);
    queue.emplace(5);
    queue.emplace(6);
    queue.emplace(7);

    std::vector<int> collected;
    for (int value : queue) {
        collected.push_back(value);
    }

    std::vector<int> expected{5, 6, 7};
    EXPECT_EQ(collected, expected);
}

TEST(PmrQueueTest, HandlesComplexTypes) {
    struct Record {
        std::pmr::string name;
        int count;
        double weight;
    };

    CustomBlockMemoryResource resource(2048);
    std::pmr::polymorphic_allocator<char> string_alloc(&resource);
    PmrQueue<Record> queue(&resource);

    queue.emplace(Record{std::pmr::string("Alpha", string_alloc), 10, 1.5});
    queue.emplace(Record{std::pmr::string("Beta", string_alloc), 12, 2.5});

    EXPECT_EQ(queue.front().name, "Alpha");
    queue.pop();
    EXPECT_EQ(queue.front().name, "Beta");
}

TEST(PmrQueueTest, ReusesFreedMemory) {
    CustomBlockMemoryResource resource(128);
    PmrQueue<int> queue(&resource);

    for (int cycle = 0; cycle < 20; ++cycle) {
        queue.push(cycle);
        queue.pop();
    }

    EXPECT_TRUE(queue.empty());
    queue.push(42);
    EXPECT_EQ(queue.front(), 42);
}

TEST(PmrQueueTest, PopOnEmptyThrows) {
    CustomBlockMemoryResource resource(64);
    PmrQueue<int> queue(&resource);
    EXPECT_THROW(queue.pop(), std::out_of_range);
}

TEST(PmrQueueTest, FrontOnEmptyThrows) {
    CustomBlockMemoryResource resource(64);
    PmrQueue<int> queue(&resource);
    EXPECT_THROW(queue.front(), std::out_of_range);
}

TEST(FixedMemoryResourceTest, RespectsAlignment) {
    struct alignas(32) Aligned {
        std::byte data[32];
    };

    CustomBlockMemoryResource resource(512);
    std::pmr::polymorphic_allocator<Aligned> alloc(&resource);
    Aligned* p = alloc.allocate(1);
    auto address = reinterpret_cast<std::uintptr_t>(p);
    EXPECT_EQ(address % alignof(Aligned), 0u);
    alloc.deallocate(p, 1);
}

TEST(FixedMemoryResourceTest, ReusesSameOffset) {
    CustomBlockMemoryResource resource(128);
    std::pmr::polymorphic_allocator<std::byte> alloc(&resource);

    std::byte* first = alloc.allocate(16);
    std::byte* second = alloc.allocate(16);
    alloc.deallocate(first, 16);

    std::byte* reused = alloc.allocate(8);
    EXPECT_EQ(reused, first);

    alloc.deallocate(second, 16);
    alloc.deallocate(reused, 8);
}

TEST(FixedMemoryResourceTest, ThrowsOnOverflow) {
    CustomBlockMemoryResource resource(32);
    std::pmr::polymorphic_allocator<std::byte> alloc(&resource);

    std::byte* a = alloc.allocate(16);
    std::byte* b = alloc.allocate(16);
    EXPECT_NE(a, nullptr);
    EXPECT_NE(b, nullptr);
    EXPECT_THROW(static_cast<void>(alloc.allocate(1)), std::bad_alloc);

    alloc.deallocate(a, 16);
    alloc.deallocate(b, 16);
}