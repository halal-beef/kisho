#include <core/memory.h>

int memcmp(const void *left, const void *right, size_t size)
{
	const uint8_t *a = left;
	const uint8_t *b = right;
	size_t index;

	for (index = 0; index < size; ++index) {
		if (a[index] != b[index])
			return (int)a[index] - (int)b[index];
	}
	return 0;
}
