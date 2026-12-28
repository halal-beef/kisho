#include <core/memory.h>
#include <stddef.h>
#include <stdint.h>

typedef uint64_t copy_word_t __attribute__((__may_alias__));

void *memcpy(void *destination, const void *source, size_t size)
{
	uint8_t *out = destination;
	const uint8_t *in = source;
	uintptr_t alignment = (uintptr_t)out | (uintptr_t)in;

	if ((alignment & (sizeof(copy_word_t) - 1)) == 0) {
		while (size >= sizeof(copy_word_t)) {
			*(copy_word_t *)out = *(const copy_word_t *)in;
			out += sizeof(copy_word_t);
			in += sizeof(copy_word_t);
			size -= sizeof(copy_word_t);
		}
	}
	while (size) {
		*out++ = *in++;
		size--;
	}
	return destination;
}

void *memset(void *destination, int value, size_t size)
{
	uint8_t *out = destination;
	size_t index;

	for (index = 0; index < size; ++index)
		out[index] = (uint8_t)value;
	return destination;
}
