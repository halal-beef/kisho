#include <drivers/ect/ect.h>

typedef struct {
	uint8_t *image;
	uint32_t input_size;
	uint32_t capacity;
	uint32_t allocated;
	uint64_t address;
	int failed;
} ect_native_state_t;

enum ect_native_kind {
	ECT_NATIVE_UNKNOWN,
	ECT_NATIVE_PLL,
	ECT_NATIVE_DVFS,
	ECT_NATIVE_ASV,
	ECT_NATIVE_GEN,
	ECT_NATIVE_NEWTIME,
	ECT_NATIVE_THERMAL,
	ECT_NATIVE_MINLOCK,
	ECT_NATIVE_MARGIN,
	ECT_NATIVE_MR4,
	ECT_NATIVE_RCC,
	ECT_NATIVE_TIMING,
	ECT_NATIVE_BIN
};

static uint32_t native_get32(const uint8_t *data)
{
	return (uint32_t)data[0] | (uint32_t)data[1] << 8 |
	       (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

static void native_put32(ect_native_state_t *state, uint32_t offset, uint32_t value)
{
	uint32_t index;

	if (state->failed)
		return;

	for (index = 0; index < 4; ++index)
		state->image[offset + index] = (uint8_t)(value >> (index * 8));
}

static void native_put64(ect_native_state_t *state, uint32_t offset, uint64_t value)
{
	native_put32(state, offset, (uint32_t)value);
	native_put32(state, offset + 4, (uint32_t)(value >> 32));
}

static void native_pointer(ect_native_state_t *state, uint32_t offset, uint32_t target)
{
	native_put64(state, offset, state->address + target);
}

static uint32_t native_take(ect_native_state_t *state, uint32_t *cursor, uint64_t length)
{
	uint32_t offset = *cursor;

	if (offset > state->input_size || length > state->input_size - offset) {
		state->failed = 1;
		return 0;
	}

	*cursor += (uint32_t)length;
	return offset;
}

static uint32_t native_integer(ect_native_state_t *state, uint32_t *cursor)
{
	uint32_t offset = native_take(state, cursor, 4);

	return state->failed ? 0 : native_get32(state->image + offset);
}

static void native_copy_integer(ect_native_state_t *state, uint32_t *cursor, uint32_t destination)
{
	uint32_t value = native_integer(state, cursor);

	native_put32(state, destination, value);
}

static uint32_t native_string(ect_native_state_t *state, uint32_t *cursor)
{
	uint32_t length = native_integer(state, cursor);

	return native_take(state, cursor, ((uint64_t)length + 4) & ~((uint64_t)3));
}

static uint32_t native_alloc(ect_native_state_t *state, uint64_t length)
{
	uint32_t offset = state->allocated;
	uint64_t end = ((uint64_t)offset + length + 7) & ~((uint64_t)7);

	if (state->failed || end > state->capacity) {
		state->failed = 1;
		return 0;
	}

	state->allocated = (uint32_t)end;
	return offset;
}

static enum ect_native_kind native_kind(ect_native_state_t *state, uint32_t name)
{
	static const char *const names[] = { "",	"PLL",	   "DVFS",
					    				 "ASV",	"GEN",	   "NEWTIME",
					    				 "THERMAL", "MINLOCK", "MARGIN",
					    				 "MR4",	"RCC",	   "TIMING",
					    				 "BIN" };
	uint32_t kind;

	for (kind = 1; kind < sizeof(names) / sizeof(names[0]); ++kind) {
		uint32_t index = 0;

		while (name + index < state->input_size && state->image[name + index] == (uint8_t)names[kind][index]) {
			if (names[kind][index] == '\0')
				return (enum ect_native_kind)kind;

			++index;
		}
	}
	return ECT_NATIVE_UNKNOWN;
}

static void native_dvfs(ect_native_state_t *state, uint32_t record, uint32_t cursor, uint32_t version)
{
	uint32_t mode = 1;
	uint32_t clocks;
	uint32_t levels;

	native_copy_integer(state, &cursor, record + 0xc);
	native_copy_integer(state, &cursor, record + 0x10);

	if (version >= 2) {
		native_copy_integer(state, &cursor, record + 0x14);
		native_copy_integer(state, &cursor, record + 0x18);
	} else {
		native_put32(state, record + 0x14, 0xffffffff);
		native_put32(state, record + 0x18, 0xffffffff);
	}

	if (version >= 3)
		mode = native_integer(state, &cursor);

	native_put32(state, record + 0x24, mode);

	clocks = native_integer(state, &cursor);
	levels = native_integer(state, &cursor);

	native_put32(state, record + 0x1c, clocks);
	native_put32(state, record + 0x20, levels);

	if (mode == 2) {
		native_put64(state, record + 0x28, 0);
		native_pointer(state, record + 0x30, cursor);
		native_take(state, &cursor, (uint64_t)clocks * 4);
	} else if (mode == 1) {
		uint32_t pointers = native_alloc(state, (uint64_t)clocks * 8);
		uint32_t index;

		native_pointer(state, record + 0x28, pointers);
		native_put64(state, record + 0x30, 0);
		for (index = 0; index < clocks && !state->failed; ++index) {
			uint32_t name = native_string(state, &cursor);
			native_pointer(state, pointers + index * 8, name);
		}
	}

	native_pointer(state, record + 0x38, cursor);
	native_take(state, &cursor, (uint64_t)levels * 8);
	native_pointer(state, record + 0x40, cursor);
}

static void native_voltage(ect_native_state_t *state, uint32_t record, uint32_t cursor, uint32_t version, int rcc)
{
	uint32_t groups = native_integer(state, &cursor);
	uint32_t levels = native_integer(state, &cursor);
	uint32_t tables = native_integer(state, &cursor);
	uint32_t stride = rcc ? 0x18 : 0x30;
	uint32_t records;
	uint32_t index;
	uint64_t cells = (uint64_t)groups * levels;

	native_put32(state, record + 0xc, groups);
	native_put32(state, record + 0x10, levels);
	native_put32(state, record + 0x14, tables);
	native_pointer(state, record + 0x18, cursor);
	native_take(state, &cursor, (uint64_t)levels * 4);

	records = native_alloc(state, (uint64_t)tables * stride);

	native_pointer(state, record + 0x20, records);

	for (index = 0; index < tables && !state->failed; ++index) {
		uint32_t table = records + index * stride;

		native_copy_integer(state, &cursor, table);

		if (rcc) {
			native_pointer(state, table + (version < 2 ? 8 : 0x10), cursor);
			native_take(state, &cursor, cells * (version < 2 ? 4 : 1));
			continue;
		}

		if (version < 2) {
			native_put32(state, table + 4, 0xffffffff);
			native_put32(state, table + 8, 0xffffffff);
			native_put64(state, table + 0x10, 0);
		} else {
			native_copy_integer(state, &cursor, table + 4);
			native_copy_integer(state, &cursor, table + 8);
			native_pointer(state, table + 0x10, cursor);
			native_take(state, &cursor, (uint64_t)levels * 4);
		}

		if (version < 3) {
			native_pointer(state, table + 0x18, cursor);
			native_put64(state, table + 0x20, 0);
			native_put32(state, table + 0x28, 0);
			native_take(state, &cursor, cells * 4);
		} else {
			native_put64(state, table + 0x18, 0);
			native_pointer(state, table + 0x20, cursor);
			native_put32(state, table + 0x28, 0x186a);
			native_take(state, &cursor, (cells + 3) & ~((uint64_t)3));
		}
	}
}

static void native_section(ect_native_state_t *state, uint32_t section, enum ect_native_kind kind)
{
	uint32_t cursor = section;
	uint32_t header = native_alloc(state, 0x18);
	uint32_t version = native_integer(state, &cursor);
	uint32_t version_code = native_integer(state, &cursor);
	uint32_t count = native_integer(state, &cursor);
	uint32_t stride = 0x20;
	uint32_t records;
	uint32_t index;

	native_put32(state, header, version);
	native_put32(state, header + 4, version_code);
	native_put32(state, header + 8, count);

	if (kind == ECT_NATIVE_MR4) {
		native_pointer(state, header + 0x10, cursor);
		return;
	}

	if (kind == ECT_NATIVE_DVFS)
		stride = 0x48;
	else if (kind == ECT_NATIVE_ASV || kind == ECT_NATIVE_RCC || kind == ECT_NATIVE_TIMING)
		stride = 0x28;
	else if (kind == ECT_NATIVE_MARGIN)
		stride = 0x30;
	else if (kind == ECT_NATIVE_THERMAL || kind == ECT_NATIVE_MINLOCK || kind == ECT_NATIVE_BIN)
		stride = 0x18;

	records = native_alloc(state, (uint64_t)count * stride);

	native_pointer(state, header + 0x10, records);

	for (index = 0; index < count && !state->failed; ++index) {
		uint32_t record = records + index * stride;

		if (kind == ECT_NATIVE_NEWTIME) {
			uint32_t key = native_take(state, &cursor, 8);
			native_put32(state, record, native_get32(state->image + key));
			native_put32(state, record + 4, native_get32(state->image + key + 4));
		} else if (kind == ECT_NATIVE_TIMING) {
			uint32_t key = native_integer(state, &cursor);
			native_put32(state, record, key);
			native_put64(state, record + 8, key);
			if (version >= 3)
				native_copy_integer(state, &cursor, record + 0xc);
		} else {
			uint32_t name = native_string(state, &cursor);
			native_pointer(state, record, name);
		}
	
		native_copy_integer(state, &cursor, record + (kind == ECT_NATIVE_TIMING ? 0x10 : 8));
	}
	for (index = 0; index < count && !state->failed; ++index) {
		uint32_t record = records + index * stride;
		uint32_t offset_field = kind == ECT_NATIVE_TIMING ? 0x10 : 8;
		uint64_t start = (uint64_t)section + native_get32(state->image + record + offset_field);

		if (start > state->input_size) {
			state->failed = 1;
			break;
		}

		cursor = (uint32_t)start;
		if (kind == ECT_NATIVE_DVFS) {
			native_dvfs(state, record, cursor, version);
		} else if (kind == ECT_NATIVE_ASV || kind == ECT_NATIVE_RCC) {
			native_voltage(state, record, cursor, version, kind == ECT_NATIVE_RCC);
		} else if (kind == ECT_NATIVE_THERMAL) {
			uint32_t entries = native_integer(state, &cursor);
			uint32_t data = native_alloc(state, (uint64_t)entries * 0x14);
			uint32_t word;

			native_put32(state, record + 0xc, entries);
			native_pointer(state, record + 0x10, data);

			for (word = 0; (uint64_t)word < (uint64_t)entries * 5 && !state->failed; ++word)
				native_copy_integer(state, &cursor, data + word * 4);
		} else if (kind == ECT_NATIVE_MARGIN) {
			native_copy_integer(state, &cursor, record + 0xc);
			native_copy_integer(state, &cursor, record + 0x10);

			native_put64(state, record + 0x18, 0);
			native_put64(state, record + 0x20, 0);

			native_pointer(state, record + (version < 2 ? 0x18 : 0x20), cursor);

			if (version >= 2)
				native_put32(state, record + 0x28, 0x186a);
		} else {
			uint32_t field = kind == ECT_NATIVE_TIMING ? 0x14 : 0xc;
			uint32_t words = kind == ECT_NATIVE_NEWTIME ? 3 : 2;
			uint32_t word;

			if (kind == ECT_NATIVE_MINLOCK || kind == ECT_NATIVE_BIN)
				words = 1;

			for (word = 0; word < words; ++word)
				native_copy_integer(state, &cursor, record + field + word * 4);

			native_pointer(state, record + (stride == 0x18 ? 0x10 : kind == ECT_NATIVE_TIMING ? 0x20 : 0x18), cursor);
		}
	}
}

int ect_materialize_native(const ect_image_view_t *view, uint8_t *storage, uint64_t runtime_address, uint32_t *used)
{
	ect_header_t header;
	ect_native_state_t state;
	uint32_t cursor = 16;
	uint32_t index;
	uint64_t start;

	if (storage == 0 || view == 0 || view->image != storage || ect_parse_header(view, &header) != 0)
		return -1;

	start = ((uint64_t)header.image_size + 16 + 4 + 7) & ~((uint64_t)7);
	if (start > view->image_size)
		return -1;

	state = (ect_native_state_t)
			{ storage,
			  header.image_size,
			  view->image_size, (uint32_t)start,
			  runtime_address,
			  0
			};

	for (index = 0; index < header.header_count && !state.failed; ++index) {
		uint32_t name = native_string(&state, &cursor);
		uint32_t section = native_integer(&state, &cursor);
		enum ect_native_kind kind = native_kind(&state, name);

		if (kind != ECT_NATIVE_UNKNOWN && !state.failed)
			native_section(&state, section, kind);
	}
	if (state.failed)
		return -1;

	if (used != 0)
		*used = state.allocated;
	return 0;
}
