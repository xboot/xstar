/*
 * Copyright(c) Jianjun Jiang <8192542@qq.com>
 * Mobile phone: +86-18665388956
 * QQ: 8192542
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <xos/xos.h>
#include <libx/jpegd.h>

#define JPEGD_MAX_COMPONENTS	(4)
#define JPEGD_MAX_BLOCKS		(10)

struct jpegd_huffman_t {
	uint8_t count[17];
	uint8_t symbol[256];
	int valid;
};

struct jpegd_component_t {
	uint8_t id;
	uint8_t h;
	uint8_t v;
	uint8_t tq;
	uint8_t td;
	uint8_t ta;
	int dc;
	int blocks_x;
	int blocks_y;
	int stride;
	uint8_t * samples;
};

struct jpegd_t {
	const uint8_t * data;
	size_t size;
	size_t offset;
	uint16_t quant[4][64];
	uint8_t quant_valid[4];
	struct jpegd_huffman_t huff_dc[4];
	struct jpegd_huffman_t huff_ac[4];
	struct jpegd_component_t comp[JPEGD_MAX_COMPONENTS];
	int width;
	int height;
	int ncomp;
	int max_h;
	int max_v;
	int restart_interval;
	int adobe_transform;
	int has_adobe;
	int decoded;
};

struct jpegd_bits_t {
	const uint8_t * data;
	size_t size;
	size_t offset;
	uint32_t bits;
	int count;
	int marker;
	int error;
};

static const uint8_t jpegd_zigzag[64] = {
	0, 1, 8, 16, 9, 2, 3, 10,
	17, 24, 32, 25, 18, 11, 4, 5,
	12, 19, 26, 33, 40, 48, 41, 34,
	27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36,
	29, 22, 15, 23, 30, 37, 44, 51,
	58, 59, 52, 45, 38, 31, 39, 46,
	53, 60, 61, 54, 47, 55, 62, 63,
};

static const int16_t jpegd_idct_matrix[8][8] = {
	{ 2896, 2896, 2896, 2896, 2896, 2896, 2896, 2896 },
	{ 4017, 3406, 2276, 799, -799, -2276, -3406, -4017 },
	{ 3784, 1567, -1567, -3784, -3784, -1567, 1567, 3784 },
	{ 3406, -799, -4017, -2276, 2276, 4017, 799, -3406 },
	{ 2896, -2896, -2896, 2896, 2896, -2896, -2896, 2896 },
	{ 2276, -4017, 799, 3406, -3406, -799, 4017, -2276 },
	{ 1567, -3784, 3784, -1567, -1567, 3784, -3784, 1567 },
	{ 799, -2276, 3406, -4017, 4017, -3406, 2276, -799 },
};

static const uint8_t jpegd_dc_luma_count[17] = {
	0, 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
};

static const uint8_t jpegd_dc_luma_symbol[12] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
};

static const uint8_t jpegd_dc_chroma_count[17] = {
	0, 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
};

static const uint8_t jpegd_dc_chroma_symbol[12] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
};

static const uint8_t jpegd_ac_luma_count[17] = {
	0, 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d,
};

static const uint8_t jpegd_ac_luma_symbol[162] = {
	0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
	0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0,
	0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
	0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
	0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
	0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
	0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
	0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
	0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
	0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
	0xf9, 0xfa,
};

static const uint8_t jpegd_ac_chroma_count[17] = {
	0, 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77,
};

static const uint8_t jpegd_ac_chroma_symbol[162] = {
	0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
	0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0,
	0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
	0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
	0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
	0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
	0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5,
	0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3,
	0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
	0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
	0xf9, 0xfa,
};

static uint16_t jpegd_be16(const uint8_t * p)
{
	return ((uint16_t)p[0] << 8) | p[1];
}

static int jpegd_huffman_set(struct jpegd_huffman_t * h, const uint8_t * count, const uint8_t * symbol, int total)
{
	int left = 1;
	int n = 0;

	for(int i = 1; i <= 16; i++)
	{
		left = (left << 1) - count[i];
		if(left < 0)
			return 0;
		n += count[i];
	}
	if(n <= 0 || n > 256 || n != total)
		return 0;
	xos_memcpy(h->count, count, 17);
	xos_memcpy(h->symbol, symbol, n);
	h->valid = 1;
	return 1;
}

static void jpegd_default_huffman(struct jpegd_t * j)
{
	jpegd_huffman_set(&j->huff_dc[0], jpegd_dc_luma_count, jpegd_dc_luma_symbol, 12);
	jpegd_huffman_set(&j->huff_dc[1], jpegd_dc_chroma_count, jpegd_dc_chroma_symbol, 12);
	jpegd_huffman_set(&j->huff_ac[0], jpegd_ac_luma_count, jpegd_ac_luma_symbol, 162);
	jpegd_huffman_set(&j->huff_ac[1], jpegd_ac_chroma_count, jpegd_ac_chroma_symbol, 162);
}

static int jpegd_find_marker(struct jpegd_t * j)
{
	while(j->offset < j->size && j->data[j->offset] != 0xff)
		j->offset++;
	while(j->offset < j->size && j->data[j->offset] == 0xff)
		j->offset++;
	if(j->offset >= j->size || j->data[j->offset] == 0x00)
		return -1;
	return j->data[j->offset++];
}

static int jpegd_segment(struct jpegd_t * j, const uint8_t ** data, size_t * size)
{
	uint16_t length;

	if(j->size - j->offset < 2)
		return 0;
	length = jpegd_be16(j->data + j->offset);
	if(length < 2 || (size_t)length > j->size - j->offset)
		return 0;
	*data = j->data + j->offset + 2;
	*size = length - 2;
	j->offset += length;
	return 1;
}

static int jpegd_parse_dqt(struct jpegd_t * j, const uint8_t * data, size_t size)
{
	while(size > 0)
	{
		int precision = data[0] >> 4;
		int table = data[0] & 0xf;
		size_t bytes = precision ? 128 : 64;
		data++;
		size--;
		if(table >= 4 || precision > 1 || size < bytes)
			return 0;
		for(int i = 0; i < 64; i++)
		{
			uint16_t value = precision ? jpegd_be16(data + i * 2) : data[i];
			if(value == 0)
				return 0;
			j->quant[table][jpegd_zigzag[i]] = value;
		}
		j->quant_valid[table] = 1;
		data += bytes;
		size -= bytes;
	}
	return 1;
}

static int jpegd_parse_dht(struct jpegd_t * j, const uint8_t * data, size_t size)
{
	while(size > 0)
	{
		uint8_t count[17];
		struct jpegd_huffman_t * h;
		int type;
		int table;
		int total = 0;
		if(size < 17)
			return 0;
		type = data[0] >> 4;
		table = data[0] & 0xf;
		if(type > 1 || table >= 4)
			return 0;
		count[0] = 0;
		for(int i = 1; i <= 16; i++)
		{
			count[i] = data[i];
			total += count[i];
		}
		if(total > 256 || size < (size_t)(17 + total))
			return 0;
		h = type ? &j->huff_ac[table] : &j->huff_dc[table];
		if(!jpegd_huffman_set(h, count, data + 17, total))
			return 0;
		data += 17 + total;
		size -= 17 + total;
	}
	return 1;
}

static void jpegd_free(struct jpegd_t * j)
{
	for(int i = 0; i < JPEGD_MAX_COMPONENTS; i++)
	{
		if(j->comp[i].samples)
			xos_mem_free(j->comp[i].samples);
		j->comp[i].samples = NULL;
	}
}

static int jpegd_parse_sof(struct jpegd_t * j, const uint8_t * data, size_t size)
{
	int blocks = 0;

	if(j->ncomp || size < 6 || data[0] != 8)
		return 0;
	j->height = jpegd_be16(data + 1);
	j->width = jpegd_be16(data + 3);
	j->ncomp = data[5];
	if(!j->width || !j->height || j->width > 0x7fffffff / 4 || j->height > 0x7fffffff / (j->width * 4) ||
		(j->ncomp != 1 && j->ncomp != 3 && j->ncomp != 4) || size != (size_t)(6 + j->ncomp * 3))
		return 0;
	for(int i = 0; i < j->ncomp; i++)
	{
		struct jpegd_component_t * c = &j->comp[i];
		c->id = data[6 + i * 3];
		c->h = data[7 + i * 3] >> 4;
		c->v = data[7 + i * 3] & 0xf;
		c->tq = data[8 + i * 3];
		if(!c->h || !c->v || c->h > 4 || c->v > 4 || c->tq >= 4)
			return 0;
		for(int k = 0; k < i; k++)
			if(j->comp[k].id == c->id)
				return 0;
		if(c->h > j->max_h)
			j->max_h = c->h;
		if(c->v > j->max_v)
			j->max_v = c->v;
		blocks += c->h * c->v;
	}
	if(blocks > JPEGD_MAX_BLOCKS)
		return 0;
	for(int i = 0; i < j->ncomp; i++)
	{
		struct jpegd_component_t * c = &j->comp[i];
		int mcu_x = (j->width + j->max_h * 8 - 1) / (j->max_h * 8);
		int mcu_y = (j->height + j->max_v * 8 - 1) / (j->max_v * 8);
		size_t bytes;
		c->blocks_x = mcu_x * c->h;
		c->blocks_y = mcu_y * c->v;
		c->stride = c->blocks_x * 8;
		bytes = (size_t)c->stride * c->blocks_y * 8;
		if(bytes == 0 || bytes > 0x7fffffffU)
			return 0;
		c->samples = xos_mem_malloc(bytes);
		if(!c->samples)
			return 0;
		xos_memset(c->samples, 0, bytes);
	}
	return 1;
}

static int jpegd_bits_byte(struct jpegd_bits_t * bs)
{
	int value;
	if(bs->offset >= bs->size)
	{
		bs->error = 1;
		return 0;
	}
	value = bs->data[bs->offset++];
	if(value == 0xff)
	{
		while(bs->offset < bs->size && bs->data[bs->offset] == 0xff)
			bs->offset++;
		if(bs->offset >= bs->size)
		{
			bs->error = 1;
			return 0;
		}
		value = bs->data[bs->offset++];
		if(value != 0x00)
		{
			bs->marker = value;
			bs->error = 1;
			return 0;
		}
		value = 0xff;
	}
	return value;
}

static uint32_t jpegd_bits_get(struct jpegd_bits_t * bs, int count)
{
	while(bs->count < count)
	{
		bs->bits = (bs->bits << 8) | jpegd_bits_byte(bs);
		if(bs->error)
			return 0;
		bs->count += 8;
	}
	bs->count -= count;
	return (bs->bits >> bs->count) & ((1U << count) - 1);
}

static int jpegd_huffman_decode(struct jpegd_bits_t * bs, const struct jpegd_huffman_t * h)
{
	int code = 0;
	int first = 0;
	int index = 0;

	if(!h->valid)
		return -1;
	for(int length = 1; length <= 16; length++)
	{
		int count;
		code = (code << 1) | jpegd_bits_get(bs, 1);
		if(bs->error)
			return -1;
		count = h->count[length];
		if(code - first < count)
			return h->symbol[index + code - first];
		index += count;
		first = (first + count) << 1;
	}
	return -1;
}

static int jpegd_extend(uint32_t value, int bits)
{
	if(bits && value < (1U << (bits - 1)))
		return (int)value - ((1 << bits) - 1);
	return value;
}

static void jpegd_idct(const int32_t * block, uint8_t * output, int stride)
{
	int64_t tmp[64];

	for(int v = 0; v < 8; v++)
	{
		for(int x = 0; x < 8; x++)
		{
			int64_t sum = 0;
			for(int u = 0; u < 8; u++)
				sum += (int64_t)block[v * 8 + u] * jpegd_idct_matrix[u][x];
			tmp[v * 8 + x] = sum;
		}
	}
	for(int y = 0; y < 8; y++)
	{
		for(int x = 0; x < 8; x++)
		{
			int64_t sum = 0;
			int value;
			for(int v = 0; v < 8; v++)
				sum += tmp[v * 8 + x] * jpegd_idct_matrix[v][y];
			value = (int)((sum + (1LL << 25)) >> 26) + 128;
			output[y * stride + x] = XCLAMP(value, 0, 255);
		}
	}
}

static int jpegd_decode_block(struct jpegd_t * j, struct jpegd_bits_t * bs, struct jpegd_component_t * c, int bx, int by)
{
	int32_t block[64];
	int symbol;
	int size;
	int k;

	if(c->tq >= 4 || !j->quant_valid[c->tq] || c->td >= 4 || c->ta >= 4)
		return 0;
	xos_memset(block, 0, sizeof(block));
	symbol = jpegd_huffman_decode(bs, &j->huff_dc[c->td]);
	if(symbol < 0 || symbol > 11)
		return 0;
	size = symbol;
	c->dc += jpegd_extend(jpegd_bits_get(bs, size), size);
	if(bs->error)
		return 0;
	block[0] = c->dc * j->quant[c->tq][0];
	for(k = 1; k < 64;)
	{
		int run;
		symbol = jpegd_huffman_decode(bs, &j->huff_ac[c->ta]);
		if(symbol < 0)
			return 0;
		if(symbol == 0)
			break;
		run = symbol >> 4;
		size = symbol & 0xf;
		if(size == 0)
		{
			if(run != 15)
				return 0;
			k += 16;
			continue;
		}
		k += run;
		if(k >= 64 || size > 10)
			return 0;
		block[jpegd_zigzag[k]] = jpegd_extend(jpegd_bits_get(bs, size), size) * j->quant[c->tq][jpegd_zigzag[k]];
		if(bs->error)
			return 0;
		k++;
	}
	jpegd_idct(block, c->samples + by * 8 * c->stride + bx * 8, c->stride);
	return 1;
}

static int jpegd_restart(struct jpegd_bits_t * bs, int expected)
{
	bs->bits = 0;
	bs->count = 0;
	bs->error = 0;
	bs->marker = 0;
	while(bs->offset < bs->size && bs->data[bs->offset] != 0xff)
		bs->offset++;
	while(bs->offset < bs->size && bs->data[bs->offset] == 0xff)
		bs->offset++;
	if(bs->offset >= bs->size || bs->data[bs->offset++] != 0xd0 + expected)
		return 0;
	return 1;
}

static int jpegd_decode_scan(struct jpegd_t * j, const uint8_t * data, size_t size)
{
	struct jpegd_component_t * scan[JPEGD_MAX_COMPONENTS];
	struct jpegd_bits_t bs;
	int nscan;
	int units_x;
	int units_y;
	int restart_count = 0;
	int restart_index = 0;

	if(!j->ncomp || size < 4)
		return 0;
	nscan = data[0];
	if(nscan < 1 || nscan > j->ncomp || size != (size_t)(1 + nscan * 2 + 3))
		return 0;
	for(int i = 0; i < nscan; i++)
	{
		int id = data[1 + i * 2];
		int tables = data[2 + i * 2];
		scan[i] = NULL;
		for(int k = 0; k < j->ncomp; k++)
			if(j->comp[k].id == id)
				scan[i] = &j->comp[k];
		if(!scan[i] || tables >> 4 >= 4 || (tables & 0xf) >= 4)
			return 0;
		for(int k = 0; k < i; k++)
			if(scan[k] == scan[i])
				return 0;
		scan[i]->td = tables >> 4;
		scan[i]->ta = tables & 0xf;
	}
	if(data[1 + nscan * 2] != 0 || data[2 + nscan * 2] != 63 || data[3 + nscan * 2] != 0)
		return 0;
	if(nscan == 1)
	{
		units_x = (j->width * scan[0]->h + j->max_h * 8 - 1) / (j->max_h * 8);
		units_y = (j->height * scan[0]->v + j->max_v * 8 - 1) / (j->max_v * 8);
	}
	else
	{
		units_x = (j->width + j->max_h * 8 - 1) / (j->max_h * 8);
		units_y = (j->height + j->max_v * 8 - 1) / (j->max_v * 8);
	}
	xos_memset(&bs, 0, sizeof(bs));
	bs.data = j->data;
	bs.size = j->size;
	bs.offset = j->offset;
	for(int y = 0; y < units_y; y++)
	{
		for(int x = 0; x < units_x; x++)
		{
			if(j->restart_interval && restart_count == j->restart_interval)
			{
				if(!jpegd_restart(&bs, restart_index))
					return 0;
				restart_index = (restart_index + 1) & 7;
				restart_count = 0;
				for(int i = 0; i < j->ncomp; i++)
					j->comp[i].dc = 0;
			}
			for(int i = 0; i < nscan; i++)
			{
				struct jpegd_component_t * c = scan[i];
				int nh = nscan == 1 ? 1 : c->h;
				int nv = nscan == 1 ? 1 : c->v;
				for(int v = 0; v < nv; v++)
					for(int h = 0; h < nh; h++)
						if(!jpegd_decode_block(j, &bs, c, x * nh + h, y * nv + v))
							return 0;
			}
			restart_count++;
		}
	}
	j->offset = bs.offset;
	j->decoded = 1;
	return 1;
}

static int jpegd_sample(struct jpegd_t * j, int component, int x, int y)
{
	struct jpegd_component_t * c = &j->comp[component];
	int width = (j->width * c->h + j->max_h - 1) / j->max_h;
	int height = (j->height * c->v + j->max_v - 1) / j->max_v;
	int64_t fx;
	int64_t fy;
	int sx;
	int sy;
	int tx;
	int ty;
	int a;
	int b;
	int d;
	int e;

	if(c->h == j->max_h && c->v == j->max_v)
		return c->samples[y * c->stride + x];
	fx = ((int64_t)(x * 2 + 1) * c->h * 32768 / j->max_h) - 32768;
	fy = ((int64_t)(y * 2 + 1) * c->v * 32768 / j->max_v) - 32768;
	if(fx <= 0)
	{
		sx = 0;
		tx = 0;
	}
	else
	{
		sx = fx >> 16;
		tx = fx & 0xffff;
		if(sx >= width - 1)
		{
			sx = width - 1;
			tx = 0;
		}
	}
	if(fy <= 0)
	{
		sy = 0;
		ty = 0;
	}
	else
	{
		sy = fy >> 16;
		ty = fy & 0xffff;
		if(sy >= height - 1)
		{
			sy = height - 1;
			ty = 0;
		}
	}
	a = c->samples[sy * c->stride + sx];
	b = c->samples[sy * c->stride + sx + (tx ? 1 : 0)];
	d = c->samples[(sy + (ty ? 1 : 0)) * c->stride + sx];
	e = c->samples[(sy + (ty ? 1 : 0)) * c->stride + sx + (tx ? 1 : 0)];
	a = (a * (65536 - tx) + b * tx + 32768) >> 16;
	d = (d * (65536 - tx) + e * tx + 32768) >> 16;
	return (a * (65536 - ty) + d * ty + 32768) >> 16;
}

static int jpegd_clamp(int value)
{
	return XCLAMP(value, 0, 255);
}

static void jpegd_output(struct jpegd_t * j, uint8_t * pixels, int stride)
{
	int rgb = j->ncomp == 3 && ((j->comp[0].id == 'R' && j->comp[1].id == 'G' && j->comp[2].id == 'B') || (j->has_adobe && j->adobe_transform == 0));

	for(int y = 0; y < j->height; y++)
	{
		uint32_t * p = (uint32_t *)(pixels + y * stride);
		for(int x = 0; x < j->width; x++)
		{
			int a = jpegd_sample(j, 0, x, y);
			int b = j->ncomp > 1 ? jpegd_sample(j, 1, x, y) : 128;
			int c = j->ncomp > 2 ? jpegd_sample(j, 2, x, y) : 128;
			int red;
			int green;
			int blue;
			if(j->ncomp == 1)
			{
				red = a;
				green = a;
				blue = a;
			}
			else if(j->ncomp == 3 && rgb)
			{
				red = a;
				green = b;
				blue = c;
			}
			else if(j->ncomp == 3)
			{
				b -= 128;
				c -= 128;
				red = jpegd_clamp(a + ((91881 * c) >> 16));
				green = jpegd_clamp(a - ((22554 * b + 46802 * c) >> 16));
				blue = jpegd_clamp(a + ((116130 * b) >> 16));
			}
			else
			{
				int k = jpegd_sample(j, 3, x, y);
				if(j->has_adobe && j->adobe_transform == 2)
				{
					b -= 128;
					c -= 128;
					red = jpegd_clamp(a + ((91881 * c) >> 16));
					green = jpegd_clamp(a - ((22554 * b + 46802 * c) >> 16));
					blue = jpegd_clamp(a + ((116130 * b) >> 16));
					red = ((255 - red) * k + 127) / 255;
					green = ((255 - green) * k + 127) / 255;
					blue = ((255 - blue) * k + 127) / 255;
				}
				else if(j->has_adobe && j->adobe_transform == 0)
				{
					red = (a * k + 127) / 255;
					green = (b * k + 127) / 255;
					blue = (c * k + 127) / 255;
				}
				else
				{
					red = ((255 - a) * (255 - k) + 127) / 255;
					green = ((255 - b) * (255 - k) + 127) / 255;
					blue = ((255 - c) * (255 - k) + 127) / 255;
				}
			}
			p[x] = 0xff000000 | ((uint32_t)red << 16) | ((uint32_t)green << 8) | blue;
		}
	}
}

int jpegd_info(const void * buf, int len, int * width, int * height)
{
	const uint8_t * data = buf;
	size_t offset = 2;

	if(!buf || len < 4 || data[0] != 0xff || data[1] != 0xd8)
		return 0;
	while(offset + 1 < (size_t)len)
	{
		int marker;
		uint16_t length;
		while(offset < (size_t)len && data[offset] != 0xff)
			offset++;
		while(offset < (size_t)len && data[offset] == 0xff)
			offset++;
		if(offset >= (size_t)len)
			return 0;
		marker = data[offset++];
		if(marker == 0xd8 || (marker >= 0xd0 && marker <= 0xd7) || marker == 0x01)
			continue;
		if(marker == 0xd9 || offset + 2 > (size_t)len)
			return 0;
		length = jpegd_be16(data + offset);
		if(length < 2 || offset + length > (size_t)len)
			return 0;
		if(marker == 0xc0 || marker == 0xc1)
		{
			const uint8_t * p = data + offset + 2;
			int h;
			int w;
			int n;
			if(length < 8 || p[0] != 8)
				return 0;
			h = jpegd_be16(p + 1);
			w = jpegd_be16(p + 3);
			n = p[5];
			if(!w || !h || w > 0x7fffffff / 4 || h > 0x7fffffff / (w * 4) ||
				(n != 1 && n != 3 && n != 4) || length != 8 + n * 3)
				return 0;
			if(width)
				*width = w;
			if(height)
				*height = h;
			return 1;
		}
		offset += length;
	}
	return 0;
}

int jpegd_decode(const void * buf, int len, void * pixels, int stride)
{
	struct jpegd_t j;
	int result = 0;

	if(!buf || !pixels || len < 4)
		return 0;
	xos_memset(&j, 0, sizeof(j));
	j.data = buf;
	j.size = len;
	j.offset = 2;
	j.adobe_transform = -1;
	if(j.data[0] != 0xff || j.data[1] != 0xd8)
		return 0;
	jpegd_default_huffman(&j);
	for(;;)
	{
		const uint8_t * data;
		size_t size;
		int marker = jpegd_find_marker(&j);
		if(marker < 0)
			goto done;
		if(marker == 0xd9)
		{
			if(j.decoded && stride >= j.width * 4)
			{
				jpegd_output(&j, pixels, stride);
				result = 1;
			}
			goto done;
		}
		if(marker == 0xd8 || marker == 0x01 || (marker >= 0xd0 && marker <= 0xd7))
			continue;
		if(!jpegd_segment(&j, &data, &size))
			goto done;
		switch(marker)
		{
		case 0xc0:
		case 0xc1:
			if(!jpegd_parse_sof(&j, data, size) || stride < j.width * 4)
				goto done;
			break;
		case 0xc2:
			goto done;
		case 0xc4:
			if(!jpegd_parse_dht(&j, data, size))
				goto done;
			break;
		case 0xdb:
			if(!jpegd_parse_dqt(&j, data, size))
				goto done;
			break;
		case 0xdd:
			if(size != 2)
				goto done;
			j.restart_interval = jpegd_be16(data);
			break;
		case 0xda:
			if(!jpegd_decode_scan(&j, data, size))
				goto done;
			break;
		case 0xee:
			if(size >= 12 && xos_memcmp(data, "Adobe", 5) == 0)
			{
				j.has_adobe = 1;
				j.adobe_transform = data[11];
			}
			break;
		default:
			if(marker >= 0xc0 && marker <= 0xcf)
				goto done;
			break;
		}
	}
done:
	jpegd_free(&j);
	return result;
}
