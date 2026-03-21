#pragma once

#include <memory>
#include <vector>
#include <span>
#include <concepts>
#include <cstddef>
#include <type_traits>
#include <atomic>
#include <mutex>

namespace agar::memory {

    // C++20 concept for game objects that can be managed by arena allocator
    template<typename T>
    concept GameObjectType = requires(T t) {
        { t.getId() } -> std::convertible_to<uint64_t>;
        { t.getSize() } -> std::convertible_to<size_t>;
    } && std::is_destructible_v<T>;

    // Memory block header for tracking allocations
    struct alignas(std::max_align_t) BlockHeader {
        size_t size;
        bool is_free;
        BlockHeader* next;
        BlockHeader* prev;
        
        BlockHeader(size_t block_size) noexcept 
            : size(block_size), is_free(true), next(nullptr), prev(nullptr) {}
    };

    // Arena allocator with object pooling and memory reuse
    template<GameObjectType T>
    class ArenaAllocator {
    public:
        using value_type = T;
        using pointer = T*;
        using const_pointer = const T*;
        using size_type = size_t;
        using difference_type = std::ptrdiff_t;

        // Constructor with configurable arena size (default 1MB)
        explicit ArenaAllocator(size_t arena_size = 1024 * 1024);
        
        // Destructor with automatic cleanup
        ~ArenaAllocator() noexcept;

        // Non-copyable but movable
        ArenaAllocator(const ArenaAllocator&) = delete;
        ArenaAllocator& operator=(const ArenaAllocator&) = delete;
        ArenaAllocator(ArenaAllocator&& other) noexcept;
        ArenaAllocator& operator=(ArenaAllocator&& other) noexcept;

        // Core allocation interface
        [[nodiscard]] pointer allocate(size_t n = 1);
        void deallocate(pointer p, size_t n = 1) noexcept;

        // Object construction/destruction with perfect forwarding
        template<typename... Args>
        pointer construct(Args&&... args);
        
        void destroy(pointer p) noexcept;

        // Arena management
        void reset() noexcept;  // Reset entire arena for reuse
        void defragment();      // Compact fragmented memory
        
        // Statistics and monitoring
        size_t bytes_allocated() const noexcept { return bytes_allocated_.load(); }
        size_t bytes_available() const noexcept { return arena_size_ - bytes_allocated(); }
        size_t fragmentation_ratio() const noexcept;
        size_t active_objects() const noexcept { return active_objects_.load(); }

        // Memory views for efficient access
        std::span<std::byte> get_arena_view() const noexcept;
        std::span<T> get_objects_view() const noexcept;

    private:
        // Arena memory management
        std::unique_ptr<std::byte[]> arena_;
        size_t arena_size_;
        std::atomic<size_t> bytes_allocated_{0};
        std::atomic<size_t> active_objects_{0};
        
        // Free block management
        BlockHeader* free_list_head_;
        std::mutex allocation_mutex_;  // Thread-safe allocation
        
        // Object pool for reuse
        std::vector<pointer> object_pool_;
        std::mutex pool_mutex_;

        // Internal helpers
        BlockHeader* find_free_block(size_t size) noexcept;
        void split_block(BlockHeader* block, size_t size) noexcept;
        void merge_free_blocks() noexcept;
        pointer allocate_from_pool() noexcept;
        void return_to_pool(pointer p) noexcept;
    };

    // Memory pool manager for multiple allocators
    class ArenaManager {
    public:
        static ArenaManager& instance();
        
        template<GameObjectType T>
        ArenaAllocator<T>& get_allocator();
        
        void reset_all_arenas() noexcept;
        size_t total_memory_usage() const noexcept;
        
    private:
        ArenaManager() = default;
        std::mutex manager_mutex_;
        // Type-erased storage for different allocator types
        std::vector<std::unique_ptr<void, void(*)(void*)>> allocators_;
    };

    // RAII wrapper for arena-allocated objects
    template<GameObjectType T>
    class ArenaPtr {
    public:
        explicit ArenaPtr(T* ptr, ArenaAllocator<T>& allocator) noexcept
            : ptr_(ptr), allocator_(&allocator) {}
        
        ~ArenaPtr() noexcept {
            if (ptr_) {
                allocator_->destroy(ptr_);
                allocator_->deallocate(ptr_);
            }
        }

        // Non-copyable but movable
        ArenaPtr(const ArenaPtr&) = delete;
        ArenaPtr& operator=(const ArenaPtr&) = delete;
        
        ArenaPtr(ArenaPtr&& other) noexcept 
            : ptr_(std::exchange(other.ptr_, nullptr))
            , allocator_(other.allocator_) {}
        
        ArenaPtr& operator=(ArenaPtr&& other) noexcept {
            if (this != &other) {
                reset();
                ptr_ = std::exchange(other.ptr_, nullptr);
                allocator_ = other.allocator_;
            }
            return *this;
        }

        // Access operators
        T& operator*() const noexcept { return *ptr_; }
        T* operator->() const noexcept { return ptr_; }
        T* get() const noexcept { return ptr_; }
        
        explicit operator bool() const noexcept { return ptr_ != nullptr; }
        
        void reset() noexcept {
            if (ptr_) {
                allocator_->destroy(ptr_);
                allocator_->deallocate(ptr_);
                ptr_ = nullptr;
            }
        }

    private:
        T* ptr_;
        ArenaAllocator<T>* allocator_;
    };

    // Factory function for creating arena-managed objects
    template<GameObjectType T, typename... Args>
    ArenaPtr<T> make_arena_object(ArenaAllocator<T>& allocator, Args&&... args) {
        auto ptr = allocator.construct(std::forward<Args>(args)...);
        return ArenaPtr<T>(ptr, allocator);
    }

} // namespace agar::memory

// Include implementation
#include "arena_allocator_impl.hpp"