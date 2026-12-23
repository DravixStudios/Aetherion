#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <vector>
#include <map>
#include <unordered_map>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <memory_resource>

/* Pointer type aliases */
template <typename T>
using WeakRef = std::weak_ptr<T>;

template <typename T>
using SharedPtr = std::shared_ptr<T>;

template <typename T>
using UniquePtr = std::unique_ptr<T>;

/* Shared pointers */
template <typename T>
class Ref
{
  public:
	Ref() = default;
	Ref(SharedPtr<T> ptr) : m_ptr(ptr)
	{
	}
	Ref(nullptr_t) : m_ptr(nullptr)
	{
	}

	T *operator->()
	{
		return this->m_ptr.get();
	}
	const T *operator->() const
	{
		return this->m_ptr.get();
	}

	T &operator*()
	{
		return *this->m_ptr;
	}
	const T &operator*() const
	{
		return *this->m_ptr;
	}

	Ref<T> &operator=(nullptr_t)
	{
		this->m_ptr = nullptr;
		return *this;
	}

	bool operator==(const Ref<T> &other) const
	{
		return this->m_ptr == other.m_ptr;
	}
	bool operator!=(const Ref<T> &other) const
	{
		return this->m_ptr != other.m_ptr;
	}

	explicit operator bool() const
	{
		return this->m_ptr != nullptr;
	}
	bool IsValid() const
	{
		return this->m_ptr != nullptr;
	}

	SharedPtr<T> Get() const
	{
		return this->m_ptr;
	}

	template <typename U>
	Ref<U>
	As() const
	{
		return std::static_pointer_cast<U>(this->m_ptr);
	}

  private:
	SharedPtr<T> m_ptr;
};

template <typename T, typename... Args>
Ref<T>
CreateRef(Args &&...args)
{
	return Ref<T>(std::make_shared<T>(std::forward<Args>(args)...));
}

/* Common aliases */
template <typename T>
using Vector = std::pmr::vector<T>;

template <typename T>
using Deque = std::pmr::deque<T>;

template <typename K, typename V>
using Map = std::pmr::map<K, V>;

template <typename K, typename V>
using HashMap = std::pmr::unordered_map<K, V>;

using String = std::string;

using Byte = unsigned char;

/* Unsigned integers */
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

using uint = u32;

static constexpr u8 MAX_U8 = 0xFF;
static constexpr u16 MAX_U16 = 0x7FFF;
static constexpr u32 MAX_U32 = 0x7FFFFFFF;
static constexpr u64 MAX_U64 = 0x7FFFFFFFFFFFFFFF;

static constexpr u32 KB = 1024; // 1024 bytes
static constexpr u32 MB = KB * 1024;
static constexpr u32 GB = MB * 1024;

/* Fixed string struct */
template <size_t N>
struct FixedString
{
	char data[N] = {};

	FixedString() = default;

	FixedString(const char *pcData)
	{
		size_t len = std::min(std::strlen(pcData), N - 1);
		this->writtenBytes = len;
		std::snprintf(data, N, "%s", pcData);
		this->data[N - 1] = '\0';
	}

	FixedString(const String &str)
	{
		*this = str.c_str();
	}

	FixedString &operator=(const char *pcData)
	{
		std::snprintf(data, N, "%s", pcData);
		this->data[N - 1] = '\0';
		return *this;
	}

	FixedString &operator=(const String &str)
	{
		return *this = str.c_str();
	}

	String string() const
	{
		return String(this->data);
	}

	operator const char *() const
	{
		return data;
	}

	size_t Length() const
	{
		return this->writtenBytes;
	}

  private:
	size_t writtenBytes = 0;
};

using Name = FixedString<64>;
using Text = FixedString<128>;
using Path = FixedString<256>;