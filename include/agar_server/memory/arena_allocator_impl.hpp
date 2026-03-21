#pragma once

#include "arena_allocator.hpp"
#include <algorithm>
#include <cassert>
#include <new>

namespace agar::memory {

    template<GameObjectType T>
    ArenaAllocator<T>::ArenaAllocator(size_t arena_size) 
        : arena_size_(arena_size)
        , free_list_head_(nullptr) {
        
        // Allocate aligned memory for the arena
        arena_ = std::make_unique<std::byte[]>(arena_size_);
        
        // Initialize the free list with the entire arena
        free_list_head_ = reinterpret_cast<BlockHeader*>(arena_.get());
        new (free_list_head_) BlockHeader(arena_size_ - sizeof(BlockHeader));
        
        // Reserve space for object pool
        object_pool_.reserve(1000);  // Pre-allocate for performance
    }

    template<GameObjectType T>
    ArenaAllocator<T>::~ArenaAllocator() noexcept {
        reset();
    }

    template<GameObjectType T>
    ArenaAllocator<T>::ArenaAllocator(ArenaAllocator&& other) noexcept
        : arena_(std::move(other.arena_))
        , arena_size_(other.arena_size_)
        , bytes_allocated_(other.bytes_allocated_.load())
        , active_objects_(other.active_objects_.load())
        , free_list_head_(other.free_list_head_)
        , object_pool_(std::move(other.object_pool_)) {
        
        other.arena_size_ = 0;
        other.bytes_allocated_ = 0;
        other.active_objects_ = 0;
        other.free_list_head_ = nullptr;
    }

    template<GameObjectType T>
    ArenaAllocator<T>& ArenaAllocator<T>::operator=(ArenaAllocator&& other) noexcept {
        if (this != &other) {
            reset();
            
            arena_ = std::move(other.arena_);
            arena_size_ = other.arena_size_;
            bytes_allocated_ = other.bytes_allocated_.load();
            active_objects_ = other.active_objects_.load();
            free_list_head_ = other.free_list_head_;
            object_pool_ = std::move(other.object_pool_);
            
            other.arena_size_ = 0;
            other.bytes_allocated_ = 0;
            other.active_objects_ = 0;
            other.free_list_head_ = nullptr;
        }
        return *this;
    }

    template<GameObjectType T>
    typename ArenaAllocator<T>::pointer ArenaAllocator<T>::allocate(size_t n) {
        std::lock_guard<std::mutex> lock(allocation_mutex_);
        
        // Try to reuse from object pool first
        if (n == 1) {
            if (auto pooled = allocate_from_pool()) {
                return pooled;
            }
        }
        
        const size_t total_size = sizeof(T) * n;
        const size_t aligned_size = (total_size + alignof(T) - 1) & ~(alignof(T) - 1);
        
        // Find a suitable free block
        BlockHeader* block = find_free_block(aligned_size + sizeof(BlockHeader));
        if (!block) {
            throw std::bad_alloc();
        }
        
        // Split the block if it's larger than needed
        split_block(block, aligned_size + sizeof(BlockHeader));
        
        block->is_free = false;
        bytes_allocated_ += aligned_size;
        active_objects_ += n;
        
        // Return pointer to the data area (after the header)
        return reinterpret_cast<pointer>(
            reinterpret_cast<std::byte*>(block) + sizeof(BlockHeader)
        );
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::deallocate(pointer p, size_t n) noexcept {
        if (!p) return;
        
        std::lock_guard<std::mutex> lock(allocation_mutex_);
        
        // Try to return to object pool for reuse
        if (n == 1) {
            return_to_pool(p);
            return;
        }
        
        // Get the block header
        BlockHeader* block = reinterpret_cast<BlockHeader*>(
            reinterpret_cast<std::byte*>(p) - sizeof(BlockHeader)
        );
        
        assert(!block->is_free && "Double free detected");
        
        block->is_free = true;
        bytes_allocated_ -= (sizeof(T) * n);
        active_objects_ -= n;
        
        // Merge with adjacent free blocks
        merge_free_blocks();
    }

    template<GameObjectType T>
    template<typename... Args>
    typename ArenaAllocator<T>::pointer ArenaAllocator<T>::construct(Args&&... args) {
        pointer p = allocate(1);
        try {
            new (p) T(std::forward<Args>(args)...);
            return p;
        } catch (...) {
            deallocate(p, 1);
            throw;
        }
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::destroy(pointer p) noexcept {
        if (p) {
            p->~T();
            // Note: memory is not deallocated here, call deallocate separately
        }
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::reset() noexcept {
        std::lock_guard<std::mutex> lock(allocation_mutex_);
        std::lock_guard<std::mutex> pool_lock(pool_mutex_);
        
        // Destroy all objects in the pool
        for (auto ptr : object_pool_) {
            if (ptr) {
                ptr->~T();
            }
        }
        object_pool_.clear();
        
        // Reset arena to initial state
        if (arena_) {
            free_list_head_ = reinterpret_cast<BlockHeader*>(arena_.get());
            new (free_list_head_) BlockHeader(arena_size_ - sizeof(BlockHeader));
        }
        
        bytes_allocated_ = 0;
        active_objects_ = 0;
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::defragment() {
        std::lock_guard<std::mutex> lock(allocation_mutex_);
        merge_free_blocks();
    }

    template<GameObjectType T>
    size_t ArenaAllocator<T>::fragmentation_ratio() const noexcept {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(allocation_mutex_));
        
        if (bytes_allocated() == 0) return 0;
        
        size_t free_blocks = 0;
        BlockHeader* current = free_list_head_;
        
        while (current) {
            if (current->is_free) {
                ++free_blocks;
            }
            current = current->next;
        }
        
        // Return percentage of fragmentation (more free blocks = more fragmentation)
        return (free_blocks * 100) / std::max(size_t(1), active_objects());
    }

    template<GameObjectType T>
    std::span<std::byte> ArenaAllocator<T>::get_arena_view() const noexcept {
        return std::span<std::byte>(arena_.get(), arena_size_);
    }

    template<GameObjectType T>
    std::span<T> ArenaAllocator<T>::get_objects_view() const noexcept {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(pool_mutex_));
        if (object_pool_.empty()) {
            return std::span<T>();
        }
        return std::span<T>(object_pool_.data(), object_pool_.size());
    }

    // Private helper methods
    template<GameObjectType T>
    BlockHeader* ArenaAllocator<T>::find_free_block(size_t size) noexcept {
        BlockHeader* current = free_list_head_;
        BlockHeader* best_fit = nullptr;
        size_t best_size = SIZE_MAX;
        
        // First-fit with best-fit optimization
        while (current) {
            if (current->is_free && current->size >= size) {
                if (current->size < best_size) {
                    best_fit = current;
                    best_size = current->size;
                    
                    // Perfect fit found
                    if (current->size == size) {
                        break;
                    }
                }
            }
            current = current->next;
        }
        
        return best_fit;
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::split_block(BlockHeader* block, size_t size) noexcept {
        if (block->size <= size + sizeof(BlockHeader)) {
            return;  // Block too small to split
        }
        
        // Create new block for the remaining space
        BlockHeader* new_block = reinterpret_cast<BlockHeader*>(
            reinterpret_cast<std::byte*>(block) + size
        );
        
        new (new_block) BlockHeader(block->size - size);
        new_block->next = block->next;
        new_block->prev = block;
        
        if (block->next) {
            block->next->prev = new_block;
        }
        
        block->next = new_block;
        block->size = size - sizeof(BlockHeader);
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::merge_free_blocks() noexcept {
        BlockHeader* current = free_list_head_;
        
        while (current && current->next) {
            if (current->is_free && current->next->is_free) {
                // Merge current with next block
                BlockHeader* next_block = current->next;
                current->size += next_block->size + sizeof(BlockHeader);
                current->next = next_block->next;
                
                if (next_block->next) {
                    next_block->next->prev = current;
                }
            } else {
                current = current->next;
            }
        }
    }

    template<GameObjectType T>
    typename ArenaAllocator<T>::pointer ArenaAllocator<T>::allocate_from_pool() noexcept {
        std::lock_guard<std::mutex> lock(pool_mutex_);
        
        if (!object_pool_.empty()) {
            pointer p = object_pool_.back();
            object_pool_.pop_back();
            active_objects_++;
            return p;
        }
        
        return nullptr;
    }

    template<GameObjectType T>
    void ArenaAllocator<T>::return_to_pool(pointer p) noexcept {
        std::lock_guard<std::mutex> lock(pool_mutex_);
        
        // Destroy the object but keep the memory for reuse
        p->~T();
        object_pool_.push_back(p);
        active_objects_--;
    }

} // namespace agar::memory