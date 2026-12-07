#pragma once
#include <Shared.Common.h>
#include "Core/Containers.h"
#include <memory_resource>

class MemoryArena final : public std::pmr::memory_resource {
public:
	explicit MemoryArena(size_t capacity);
	~MemoryArena() override;

	MemoryArena(const MemoryArena&) = delete;
	MemoryArena& operator=(const MemoryArena&) = delete;

	void* Allocate(size_t size, size_t alignment);
	void Reset() noexcept;

	size_t Used() const noexcept { return m_offset; }
	size_t Capacity() const noexcept { return m_capacity; }
	size_t Available() const noexcept { return m_capacity - m_offset; }

protected:
	void* 
	do_allocate(std::size_t bytes, std::size_t alignment) override {
		return Allocate(bytes, alignment);
	}

	void 
	do_deallocate(void*, std::size_t, std::size_t) override {
		/* The arena doesn't free allocations individually */
	}

	bool 
	do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
		return static_cast<const std::pmr::memory_resource*>(this) == &other;
	}

private:
	Byte* m_pBuffer = nullptr;
	size_t m_capacity = 0;
	size_t m_offset = 0;
};

#define DECLARE_ARENA_ALLOCATOR()																	\
	static void* operator new(std::size_t size, MemoryArena& arena)									\
	{																								\
		return arena.Allocate(size, alignof(std::max_align_t));										\
	}																								\
	static void operator delete(void* ptr, MemoryArena& arena) noexcept								\
	{																								\
		/* No individual dealloc */																	\
	}																								\
	static void* operator new(std::size_t size, std::align_val_t alignment, MemoryArena& arena)		\
	{																								\
		return arena.Allocate(size, static_cast<std::size_t>(alignment));							\
	}																								\
	static void operator delete(void* ptr, std::align_val_t alignment, MemoryArena& arena) noexcept \
	{																								\
		/* No individual dealloc */																	\
	}																								\
	static void* operator new(std::size_t size, MemoryArena* arena)									\
	{																								\
		return arena->Allocate(size, alignof(std::max_align_t));									\
	}																								\
	static void operator delete(void* ptr, MemoryArena* arena) noexcept								\
	{																								\
		/* No individual dealloc */																	\
	}																								\
	static void* operator new(std::size_t size, std::align_val_t alignment, MemoryArena* arena)		\
	{																								\
		return arena->Allocate(size, static_cast<std::size_t>(alignment));							\
	}																								\
	static void operator delete(void* ptr, std::align_val_t alignment, MemoryArena* arena) noexcept \
	{																								\
		/* No individual dealloc */																	\
	}
