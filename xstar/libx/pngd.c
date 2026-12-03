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
#include <libx/pngd.h>

#define PNG_CHUNK(a, b, c, d)	(((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

static const uint8_t png_pass_x_origin[7] = { 0, 4, 0, 2, 0, 1, 0 };
static const uint8_t png_pass_y_origin[7] = { 0, 0, 4, 0, 2, 0, 1 };
static const uint8_t png_pass_x_step[7] = { 8, 8, 4, 4, 2, 2, 1 };
static const uint8_t png_pass_y_step[7] = { 8, 8, 8, 4, 4, 2, 2 };

struct png_bits_t {
	const uint8_t * data;
	size_t size;
	size_t offset;
	uint32_t bits;
	int count;
	int error;
};

struct png_huffman_t {
	uint16_t count[16];
	uint16_t symbol[288];
};

static uint32_t png_read_bits(struct png_bits_t * bs, int count)
{
	while(bs->count < count)
	{
		if(bs->offset >= bs->size)
		{
			bs->error = 1;
			return 0;
		}
		bs->bits |= (uint32_t)bs->data[bs->offset++] << bs->count;
		bs->count += 8;
	}
	uint32_t value = bs->bits & ((1U << count) - 1);
	bs->bits >>= count;
	bs->count -= count;
	return value;
}

static int png_huffman_build(struct png_huffman_t * h, const uint8_t * lengths, int count)
{
	uint16_t offset[16];
	int left = 1;

	xos_memset(h, 0, sizeof(struct png_huffman_t));
	for(int i = 0; i < count; i++)
	{
		if(lengths[i] > 15)
			return 0;
		h->count[lengths[i]]++;
	}
	if(h->count[0] == count)
		return 0;
	for(int i = 1; i <= 15; i++)
	{
		left <<= 1;
		left -= h->count[i];
		if(left < 0)
			return 0;
	}
	offset[1] = 0;
	for(int i = 1; i < 15; i++)
		offset[i + 1] = offset[i] + h->count[i];
	for(int i = 0; i < count; i++)
	{
		if(lengths[i] != 0)
			h->symbol[offset[lengths[i]]++] = i;
	}
	return 1;
}

static int png_huffman_decode(struct png_bits_t * bs, const struct png_huffman_t * h)
{
	int code = 0;
	int first = 0;
	int index = 0;

	for(int len = 1; len <= 15; len++)
	{
		code |= png_read_bits(bs, 1);
		if(bs->error)
			return -1;
		int count = h->count[len];
		if(code - count < first)
			return h->symbol[index + code - first];
		index += count;
		first += count;
		first <<= 1;
		code <<= 1;
	}
	return -1;
}

static int png_inflate_codes(struct png_bits_t * bs, const struct png_huffman_t * litlen, const struct png_huffman_t * dist, uint8_t * output, size_t output_size, size_t * output_offset)
{
	static const uint16_t length_base[29] = {
		3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27,
		31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
	};
	static const uint8_t length_extra[29] = {
		0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
		2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
	};
	static const uint16_t distance_base[30] = {
		1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
		193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
		6145, 8193, 12289, 16385, 24577,
	};
	static const uint8_t distance_extra[30] = {
		0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
		6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
	};
	for(;;)
	{
		int symbol = png_huffman_decode(bs, litlen);
		if(symbol < 0)
			return 0;
		if(symbol < 256)
		{
			if(*output_offset >= output_size)
				return 0;
			output[(*output_offset)++] = symbol;
		}
		else if(symbol == 256)
		{
			return 1;
		}
		else
		{
			symbol -= 257;
			if(symbol < 0 || symbol >= 29)
				return 0;
			size_t length = length_base[symbol] + png_read_bits(bs, length_extra[symbol]);
			if(!dist)
				return 0;
			symbol = png_huffman_decode(bs, dist);
			if(bs->error || symbol < 0 || symbol >= 30)
				return 0;
			size_t distance = distance_base[symbol] + png_read_bits(bs, distance_extra[symbol]);
			if(bs->error || distance > *output_offset || length > output_size - *output_offset)
				return 0;
			for(size_t i = 0; i < length; i++)
			{
				output[*output_offset] = output[*output_offset - distance];
				(*output_offset)++;
			}
		}
	}
	return 0;
}

static int png_inflate_fixed(struct png_bits_t * bs, uint8_t * output, size_t output_size, size_t * output_offset)
{
	struct png_huffman_t litlen;
	struct png_huffman_t dist;
	uint8_t lengths[288];
	uint8_t distances[32];
	int i;

	for(i = 0; i <= 143; i++)
		lengths[i] = 8;
	for(; i <= 255; i++)
		lengths[i] = 9;
	for(; i <= 279; i++)
		lengths[i] = 7;
	for(; i <= 287; i++)
		lengths[i] = 8;
	for(i = 0; i < 32; i++)
		distances[i] = 5;
	if(!png_huffman_build(&litlen, lengths, 288) || !png_huffman_build(&dist, distances, 32))
		return 0;
	return png_inflate_codes(bs, &litlen, &dist, output, output_size, output_offset);
}

static int png_inflate_dynamic(struct png_bits_t * bs, uint8_t * output, size_t output_size, size_t * output_offset)
{
	static const uint8_t order[19] = {
		16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
	};
	struct png_huffman_t codes;
	struct png_huffman_t litlen;
	struct png_huffman_t dist;
	uint8_t code_lengths[19];
	uint8_t lengths[288 + 32];
	int nlit = png_read_bits(bs, 5) + 257;
	int ndist = png_read_bits(bs, 5) + 1;
	int ncode = png_read_bits(bs, 4) + 4;
	int total = nlit + ndist;
	int symbol;
	int repeat;
	int has_dist = 0;
	int i;

	if(bs->error || nlit > 286 || ndist > 32)
		return 0;
	xos_memset(code_lengths, 0, sizeof(code_lengths));
	for(i = 0; i < ncode; i++)
		code_lengths[order[i]] = png_read_bits(bs, 3);
	if(bs->error || !png_huffman_build(&codes, code_lengths, 19))
		return 0;
	for(i = 0; i < total;)
	{
		symbol = png_huffman_decode(bs, &codes);
		if(symbol < 0)
			return 0;
		if(symbol <= 15)
		{
			lengths[i++] = symbol;
		}
		else if(symbol == 16)
		{
			if(i == 0)
				return 0;
			repeat = png_read_bits(bs, 2) + 3;
			if(bs->error || repeat > total - i)
				return 0;
			while(repeat-- > 0)
			{
				lengths[i] = lengths[i - 1];
				i++;
			}
		}
		else if(symbol == 17 || symbol == 18)
		{
			repeat = symbol == 17 ? png_read_bits(bs, 3) + 3 : png_read_bits(bs, 7) + 11;
			if(bs->error || repeat > total - i)
				return 0;
			while(repeat-- > 0)
				lengths[i++] = 0;
		}
		else
		{
			return 0;
		}
	}
	for(i = 0; i < ndist; i++)
	{
		if(lengths[nlit + i] != 0)
		{
			has_dist = 1;
			break;
		}
	}
	if(lengths[256] == 0 || !png_huffman_build(&litlen, lengths, nlit))
		return 0;
	if(has_dist && !png_huffman_build(&dist, lengths + nlit, ndist))
		return 0;
	return png_inflate_codes(bs, &litlen, has_dist ? &dist : NULL, output, output_size, output_offset);
}

static uint32_t png_adler32(const uint8_t * data, size_t size)
{
	uint32_t a = 1;
	uint32_t b = 0;
	size_t count;

	while(size > 0)
	{
		count = size > 5552 ? 5552 : size;
		size -= count;
		while(count-- > 0)
		{
			a += *data++;
			b += a;
		}
		a %= 65521;
		b %= 65521;
	}
	return (b << 16) | a;
}

static int png_zlib_inflate(const uint8_t * input, size_t input_size, uint8_t * output, size_t output_size)
{
	struct png_bits_t bs;
	size_t output_offset = 0;
	uint32_t expected;
	int final;
	int type;

	if(input_size < 6 || (input[0] & 0x0f) != 8 || (input[0] >> 4) > 7 || (((uint32_t)input[0] << 8) | input[1]) % 31 != 0 || (input[1] & 0x20))
		return 0;
	bs.data = input + 2;
	bs.size = input_size - 6;
	bs.offset = 0;
	bs.bits = 0;
	bs.count = 0;
	bs.error = 0;
	do {
		final = png_read_bits(&bs, 1);
		type = png_read_bits(&bs, 2);
		if(bs.error)
			return 0;
		if(type == 0)
		{
			bs.bits = 0;
			bs.count = 0;
			if(bs.size - bs.offset < 4)
				return 0;
			uint16_t length = bs.data[bs.offset] | ((uint16_t)bs.data[bs.offset + 1] << 8);
			uint16_t inverse = bs.data[bs.offset + 2] | ((uint16_t)bs.data[bs.offset + 3] << 8);
			bs.offset += 4;
			if((uint16_t)(length ^ 0xffff) != inverse || length > bs.size - bs.offset || length > output_size - output_offset)
				return 0;
			xos_memcpy(output + output_offset, bs.data + bs.offset, length);
			bs.offset += length;
			output_offset += length;
		}
		else if(type == 1)
		{
			if(!png_inflate_fixed(&bs, output, output_size, &output_offset))
				return 0;
		}
		else if(type == 2)
		{
			if(!png_inflate_dynamic(&bs, output, output_size, &output_offset))
				return 0;
		}
		else
		{
			return 0;
		}
	} while(!final);
	if(output_offset != output_size || bs.offset != bs.size)
		return 0;
	expected = get_unaligned_be32(input + input_size - 4);
	return png_adler32(output, output_size) == expected;
}

static int png_paeth(int a, int b, int c)
{
	int p = a + b - c;
	int pa = p > a ? p - a : a - p;
	int pb = p > b ? p - b : b - p;
	int pc = p > c ? p - c : c - p;

	if(pa <= pb && pa <= pc)
		return a;
	if(pb <= pc)
		return b;
	return c;
}

static int png_color_valid(int color_type, int bit_depth)
{
	if(color_type == 0)
		return bit_depth == 1 || bit_depth == 2 || bit_depth == 4 || bit_depth == 8 || bit_depth == 16;
	if(color_type == 2 || color_type == 4 || color_type == 6)
		return bit_depth == 8 || bit_depth == 16;
	if(color_type == 3)
		return bit_depth == 1 || bit_depth == 2 || bit_depth == 4 || bit_depth == 8;
	return 0;
}

static int png_color_channels(int color_type)
{
	if(color_type == 2)
		return 3;
	if(color_type == 4)
		return 2;
	if(color_type == 6)
		return 4;
	return 1;
}

static uint32_t png_read_sample(const uint8_t * row, uint32_t index, int bit_depth)
{
	if(bit_depth == 8)
		return row[index];
	if(bit_depth == 16)
		return get_unaligned_be16(row + (size_t)index * 2);
	return (row[(size_t)index * bit_depth >> 3] >> (8 - bit_depth - ((index * bit_depth) & 7))) & ((1U << bit_depth) - 1);
}

static uint8_t png_sample_to_byte(uint32_t sample, int bit_depth)
{
	if(bit_depth == 8)
		return sample;
	if(bit_depth == 16)
		return sample >> 8;
	return sample * 255 / ((1U << bit_depth) - 1);
}

static int png_unfilter(uint8_t * data, size_t rowbytes, uint32_t height, int bytes_per_pixel)
{
	size_t stride = rowbytes + 1;

	for(uint32_t y = 0; y < height; y++)
	{
		uint8_t * row = data + (size_t)y * stride + 1;
		uint8_t * previous = y > 0 ? row - stride : NULL;
		int filter = row[-1];
		size_t x;

		if(filter > 4)
			return 0;
		for(x = 0; x < rowbytes; x++)
		{
			int a = x >= (size_t)bytes_per_pixel ? row[x - bytes_per_pixel] : 0;
			int b = previous ? previous[x] : 0;
			int c = previous && x >= (size_t)bytes_per_pixel ? previous[x - bytes_per_pixel] : 0;

			switch(filter)
			{
			case 1:
				row[x] += a;
				break;
			case 2:
				row[x] += b;
				break;
			case 3:
				row[x] += (a + b) >> 1;
				break;
			case 4:
				row[x] += png_paeth(a, b, c);
				break;
			default:
				break;
			}
		}
	}
	return 1;
}

int pngd_info(const void * buf, int len, int * width, int * height)
{
	static const uint8_t signature[8] = { 0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a };
	const uint8_t * input = (const uint8_t *)buf;
	const uint8_t * type_data;
	const uint8_t * data;
	uint32_t w;
	uint32_t h;
	uint32_t crc;
	int color_type;
	int bit_depth;

	if(!buf || len < 33 || xos_memcmp(input, signature, 8) != 0 || get_unaligned_be32(input + 8) != 13)
		return 0;
	type_data = input + 12;
	data = type_data + 4;
	if(get_unaligned_be32(type_data) != PNG_CHUNK('I', 'H', 'D', 'R'))
		return 0;
	crc = crc32_sum(0, type_data, 4);
	crc = crc32_sum(crc, data, 13);
	if(crc != get_unaligned_be32(data + 13))
		return 0;
	w = get_unaligned_be32(data);
	h = get_unaligned_be32(data + 4);
	bit_depth = data[8];
	color_type = data[9];
	if(w == 0 || h == 0 || w > 0x1fffffff || h > 0x7fffffff || data[10] != 0 || data[11] != 0 || data[12] > 1)
		return 0;
	if(!png_color_valid(color_type, bit_depth))
		return 0;
	if(w > 0x7fffffffU / 4 || h > 0x7fffffffU / (w * 4))
		return 0;
	if(width)
		*width = w;
	if(height)
		*height = h;
	return 1;
}

int pngd_decode(const void * buf, int len, void * pixels, int stride)
{
	static const uint8_t signature[8] = { 0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a };
	const uint8_t * input = (const uint8_t *)buf;
	uint8_t palette[256 * 3];
	uint8_t alpha[256];
	uint8_t * compressed = NULL;
	uint8_t * raw = NULL;
	size_t compressed_size = 0;
	size_t compressed_offset = 0;
	size_t offset = 8;
	size_t raw_size;
	uint32_t width = 0;
	uint32_t height = 0;
	uint16_t transparent_gray = 0xffff;
	uint16_t transparent_red = 0xffff;
	uint16_t transparent_green = 0xffff;
	uint16_t transparent_blue = 0xffff;
	int color_type = -1;
	int bit_depth = 0;
	int channels = 0;
	int interlace = 0;
	int palette_count = 0;
	int seen_header = 0;
	int seen_palette = 0;
	int seen_transparency = 0;
	int seen_data = 0;
	int ended_data = 0;
	int seen_end = 0;

	if(!buf || !pixels || len < 8 || xos_memcmp(input, signature, 8) != 0)
		return 0;
	xos_memset(alpha, 0xff, sizeof(alpha));
	while(offset <= (size_t)len && (size_t)len - offset >= 12)
	{
		uint32_t length = get_unaligned_be32(input + offset);
		const uint8_t * type_data;
		const uint8_t * data;
		uint32_t type;
		uint32_t expected_crc;
		uint32_t actual_crc;
		if(length > (size_t)len - offset - 12)
			goto fail;
		type_data = input + offset + 4;
		data = type_data + 4;
		type = get_unaligned_be32(type_data);
		expected_crc = get_unaligned_be32(data + length);
		actual_crc = crc32_sum(0, type_data, 4);
		actual_crc = crc32_sum(actual_crc, data, length);
		if(actual_crc != expected_crc)
			goto fail;
		offset += (size_t)length + 12;
		if(type == PNG_CHUNK('I', 'H', 'D', 'R'))
		{
			if(seen_header || offset != 8 + 25 || length != 13)
				goto fail;
			width = get_unaligned_be32(data);
			height = get_unaligned_be32(data + 4);
			bit_depth = data[8];
			color_type = data[9];
			interlace = data[12];
			if(width == 0 || height == 0 || width > 0x1fffffff || height > 0x7fffffff || data[10] != 0 || data[11] != 0 || interlace > 1)
				goto fail;
			if(!png_color_valid(color_type, bit_depth))
				goto fail;
			channels = png_color_channels(color_type);
			if(width > 0x7fffffffU / 4 || height > 0x7fffffffU / (width * 4))
				goto fail;
			seen_header = 1;
		}
		else if(type == PNG_CHUNK('P', 'L', 'T', 'E'))
		{
			if(!seen_header || seen_palette || seen_data || color_type == 0 || color_type == 4 || length == 0 || length > sizeof(palette) || length % 3 != 0)
				goto fail;
			palette_count = length / 3;
			if(color_type == 3 && palette_count > (1 << bit_depth))
				goto fail;
			xos_memcpy(palette, data, length);
			seen_palette = 1;
		}
		else if(type == PNG_CHUNK('t', 'R', 'N', 'S'))
		{
			if(!seen_header || seen_transparency || seen_data)
				goto fail;
			if(color_type == 3)
			{
				if(palette_count == 0 || length > (uint32_t)palette_count)
					goto fail;
				xos_memcpy(alpha, data, length);
			}
			else if(color_type == 0)
			{
				if(length != 2)
					goto fail;
				transparent_gray = get_unaligned_be16(data);
				if(transparent_gray >= (1U << bit_depth))
					goto fail;
			}
			else if(color_type == 2)
			{
				if(length != 6)
					goto fail;
				transparent_red = get_unaligned_be16(data);
				transparent_green = get_unaligned_be16(data + 2);
				transparent_blue = get_unaligned_be16(data + 4);
				if((bit_depth == 8 && (transparent_red > 0xff || transparent_green > 0xff || transparent_blue > 0xff)))
					goto fail;
			}
			else
			{
				goto fail;
			}
			seen_transparency = 1;
		}
		else if(type == PNG_CHUNK('I', 'D', 'A', 'T'))
		{
			if(!seen_header || ended_data || length > (size_t)-1 - compressed_size)
				goto fail;
			compressed_size += length;
			seen_data = 1;
		}
		else if(type == PNG_CHUNK('I', 'E', 'N', 'D'))
		{
			if(!seen_data || length != 0)
				goto fail;
			seen_end = 1;
			break;
		}
		else
		{
			if(seen_data)
				ended_data = 1;
			if((type_data[0] & 0x20) == 0 || (type_data[2] & 0x20) != 0)
				goto fail;
		}
	}
	if(!seen_end || offset != (size_t)len || (color_type == 3 && palette_count == 0) || compressed_size == 0)
		goto fail;
	if(stride < (int)(width * 4))
		goto fail;
	compressed = xos_mem_malloc(compressed_size);
	if(!compressed)
		goto fail;
	for(offset = 8; offset <= (size_t)len && (size_t)len - offset >= 12;)
	{
		uint32_t length = get_unaligned_be32(input + offset);
		const uint8_t * type_data = input + offset + 4;
		const uint8_t * data = type_data + 4;

		if(get_unaligned_be32(type_data) == PNG_CHUNK('I', 'D', 'A', 'T'))
		{
			xos_memcpy(compressed + compressed_offset, data, length);
			compressed_offset += length;
		}
		offset += (size_t)length + 12;
	}
	raw_size = 0;
	for(int pass = 0; pass < (interlace ? 7 : 1); pass++)
	{
		uint32_t ox = interlace ? png_pass_x_origin[pass] : 0;
		uint32_t oy = interlace ? png_pass_y_origin[pass] : 0;
		uint32_t sx = interlace ? png_pass_x_step[pass] : 1;
		uint32_t sy = interlace ? png_pass_y_step[pass] : 1;
		uint32_t pass_width = width > ox ? (width - ox + sx - 1) / sx : 0;
		uint32_t pass_height = height > oy ? (height - oy + sy - 1) / sy : 0;
		size_t bits_per_pixel = channels * bit_depth;
		size_t rowbytes;
		size_t pass_size;

		if(pass_width == 0 || pass_height == 0)
			continue;
		if(pass_width > ((size_t)-1 - 7) / bits_per_pixel)
			goto fail;
		rowbytes = ((size_t)pass_width * bits_per_pixel + 7) >> 3;
		if(rowbytes == (size_t)-1 || pass_height > ((size_t)-1 - raw_size) / (rowbytes + 1))
			goto fail;
		pass_size = (rowbytes + 1) * pass_height;
		raw_size += pass_size;
	}
	raw = xos_mem_malloc(raw_size);
	if(!raw || !png_zlib_inflate(compressed, compressed_size, raw, raw_size))
		goto fail;
	offset = 0;
	for(int pass = 0; pass < (interlace ? 7 : 1); pass++)
	{
		uint32_t ox = interlace ? png_pass_x_origin[pass] : 0;
		uint32_t oy = interlace ? png_pass_y_origin[pass] : 0;
		uint32_t sx = interlace ? png_pass_x_step[pass] : 1;
		uint32_t sy = interlace ? png_pass_y_step[pass] : 1;
		uint32_t pass_width = width > ox ? (width - ox + sx - 1) / sx : 0;
		uint32_t pass_height = height > oy ? (height - oy + sy - 1) / sy : 0;
		size_t bits_per_pixel = channels * bit_depth;
		size_t rowbytes;
		int filter_bytes = (bits_per_pixel + 7) >> 3;

		if(pass_width == 0 || pass_height == 0)
			continue;
		rowbytes = ((size_t)pass_width * bits_per_pixel + 7) >> 3;
		if(!png_unfilter(raw + offset, rowbytes, pass_height, filter_bytes))
			goto fail;
		for(uint32_t py = 0; py < pass_height; py++)
		{
			const uint8_t * row = raw + offset + (size_t)py * (rowbytes + 1) + 1;
			uint32_t y = oy + py * sy;
			uint32_t * output = (uint32_t *)((uint8_t *)pixels + (size_t)y * stride);

			for(uint32_t px = 0; px < pass_width; px++)
			{
				uint32_t x = ox + px * sx;
				uint32_t sample = px * channels;
				uint32_t s0 = png_read_sample(row, sample, bit_depth);
				uint8_t red;
				uint8_t green;
				uint8_t blue;
				uint8_t opacity;

				if(color_type == 0)
				{
					red = png_sample_to_byte(s0, bit_depth);
					green = red;
					blue = red;
					opacity = seen_transparency && s0 == transparent_gray ? 0 : 0xff;
				}
				else if(color_type == 2)
				{
					uint32_t s1 = png_read_sample(row, sample + 1, bit_depth);
					uint32_t s2 = png_read_sample(row, sample + 2, bit_depth);

					red = png_sample_to_byte(s0, bit_depth);
					green = png_sample_to_byte(s1, bit_depth);
					blue = png_sample_to_byte(s2, bit_depth);
					opacity = seen_transparency && s0 == transparent_red && s1 == transparent_green && s2 == transparent_blue ? 0 : 0xff;
				}
				else if(color_type == 3)
				{
					if(s0 >= (uint32_t)palette_count)
						goto fail;
					red = palette[s0 * 3];
					green = palette[s0 * 3 + 1];
					blue = palette[s0 * 3 + 2];
					opacity = alpha[s0];
				}
				else if(color_type == 4)
				{
					red = png_sample_to_byte(s0, bit_depth);
					green = red;
					blue = red;
					opacity = png_sample_to_byte(png_read_sample(row, sample + 1, bit_depth), bit_depth);
				}
				else
				{
					red = png_sample_to_byte(s0, bit_depth);
					green = png_sample_to_byte(png_read_sample(row, sample + 1, bit_depth), bit_depth);
					blue = png_sample_to_byte(png_read_sample(row, sample + 2, bit_depth), bit_depth);
					opacity = png_sample_to_byte(png_read_sample(row, sample + 3, bit_depth), bit_depth);
				}
				if(opacity == 0)
				{
					red = 0;
					green = 0;
					blue = 0;
				}
				else if(opacity != 0xff)
				{
					red = XDIV255(red * opacity);
					green = XDIV255(green * opacity);
					blue = XDIV255(blue * opacity);
				}
				output[x] = ((uint32_t)opacity << 24) | ((uint32_t)red << 16) | ((uint32_t)green << 8) | blue;
			}
		}
		offset += (rowbytes + 1) * pass_height;
	}
	xos_mem_free(raw);
	xos_mem_free(compressed);
	return 1;
fail:
	xos_mem_free(raw);
	xos_mem_free(compressed);
	return 0;
}
