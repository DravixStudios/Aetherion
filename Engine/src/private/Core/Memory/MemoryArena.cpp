#include "Core/Memory/MemoryArena.h"

/* TODO: Move alignment to a config file */
static constexpr size_t ARENA_ALIGN = 64;

MemoryArena::MemoryArena(size_t capacity) 
	: m_capacity(capacity) {
	m_pBuffer = static_cast<Byte*>(::operator new(capacity, std::align_val_t(ARENA_ALIGN)));
}


MemoryArena::~MemoryArena() {
	::operator delete(m_pBuffer, std::align_val_t(ARENA_ALIGN));
}

void* MemoryArena::Allocate(size_t size, size_t alignment) {
	const uintptr_t current = reinterpret_cast<uintptr_t>(m_pBuffer) + m_offset;
	const uintptr_t aligned = (current + ALIGNMENT_MACHINE - 1) & ~(alignment - 1);

	const size_t padding = aligned - current;

	const bool bPaddingOverCapacity = padding > m_capacity - m_offset;
	const bool bSizeOverCapacity = size > m_capacity - m_offset - padding;

	if (bPaddingOverCapacity || bSizeOverCapacity) {
		ASSERT_DESC(false, "Allocation out of bounds");
		throw std::bad_alloc();
		return nullptr;
	}

	m_offset += padding + size;
	return reinterpret_cast<void*>(aligned);
}

void MemoryArena::Reset() noexcept {
	m_offset = 0;
}