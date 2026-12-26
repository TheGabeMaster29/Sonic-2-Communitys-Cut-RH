#include "kosinski.h"

#include <stdlib.h>
#include <string.h>

typedef struct
{
	unsigned char *out;
	size_t size;
	size_t capacity;
	unsigned short desc;
	unsigned int nbits;
	size_t desc_pos;
	int have_desc;
} BitWriter;

static void bw_reserve(BitWriter *w, size_t extra)
{
	if (w->size + extra <= w->capacity)
		return;
	size_t capacity = w->capacity ? w->capacity * 2 : 256;
	while (capacity < w->size + extra)
		capacity *= 2;
	w->out = realloc(w->out, capacity);
	w->capacity = capacity;
}

static void bw_ensure_desc(BitWriter *w)
{
	if (w->have_desc)
		return;
	bw_reserve(w, 2);
	w->desc_pos = w->size;
	w->out[w->size++] = 0;
	w->out[w->size++] = 0;
	w->desc = 0;
	w->nbits = 0;
	w->have_desc = 1;
}

static void bw_flush_desc(BitWriter *w)
{
	w->out[w->desc_pos] = (unsigned char)(w->desc & 0xFF);
	w->out[w->desc_pos + 1] = (unsigned char)(w->desc >> 8);
	w->have_desc = 0;
}

static void bw_put_bit(BitWriter *w, int bit)
{
	bw_ensure_desc(w);
	if (bit)
		w->desc |= (unsigned short)(1u << w->nbits);
	w->nbits++;
	if (w->nbits == 16)
		bw_flush_desc(w);
}

static void bw_put_byte(BitWriter *w, unsigned char byte)
{
	bw_ensure_desc(w);
	bw_reserve(w, 1);
	w->out[w->size++] = byte;
}

static size_t match_length(const unsigned char *data, size_t data_size, size_t pos, size_t src, size_t limit)
{
	size_t length = 0;
	while (length < limit && data[src + length] == data[pos + length])
		length++;
	return length;
}

static void best_matches(const unsigned char *data, size_t data_size, size_t pos, size_t *best256, size_t *best8k)
{
	size_t limit = data_size - pos;
	if (limit > 256)
		limit = 256;
	size_t found256 = 0;
	size_t found8k = 0;
	size_t start = pos > 0x2000 ? pos - 0x2000 : 0;
	for (size_t src = pos; src-- > start; )
	{
		if (data[src] != data[pos])
			continue;
		size_t length = match_length(data, data_size, pos, src, limit);
		if (length > found8k)
			found8k = length;
		if (pos - src <= 256 && length > found256)
			found256 = length;
		if (found8k == limit)
			break;
	}
	*best256 = found256;
	*best8k = found8k;
}

static int find_disp(const unsigned char *data, size_t pos, size_t length, size_t window, int *disp)
{
	size_t start = pos > window ? pos - window : 0;
	for (size_t src = pos; src-- > start; )
	{
		if (memcmp(data + src, data + pos, length) == 0)
		{
			*disp = (int)src - (int)pos;
			return 1;
		}
	}
	return 0;
}

unsigned char *KosinskiCompress(unsigned char *data, size_t data_size, size_t *compressed_size)
{
	size_t *cost = malloc((data_size + 1) * sizeof(size_t));
	unsigned char *kind = malloc(data_size ? data_size : 1);
	unsigned short *choice_len = malloc((data_size ? data_size : 1) * sizeof(unsigned short));
	size_t *best256 = malloc((data_size ? data_size : 1) * sizeof(size_t));
	size_t *best8k = malloc((data_size ? data_size : 1) * sizeof(size_t));

	for (size_t pos = 0; pos < data_size; pos++)
		best_matches(data, data_size, pos, &best256[pos], &best8k[pos]);

	cost[data_size] = 0;
	for (size_t pos = data_size; pos-- > 0; )
	{
		size_t best = 9 + cost[pos + 1];
		unsigned char pick_kind = 1;
		unsigned short pick_len = 1;
		size_t limit256 = best256[pos] < 5 ? best256[pos] : 5;
		for (size_t length = 2; length <= limit256; length++)
		{
			size_t c = 12 + cost[pos + length];
			if (c < best)
			{
				best = c;
				pick_kind = 2;
				pick_len = (unsigned short)length;
			}
		}
		for (size_t length = 3; length <= best8k[pos]; length++)
		{
			size_t c = (length <= 9 ? 18 : 26) + cost[pos + length];
			if (c < best)
			{
				best = c;
				pick_kind = 3;
				pick_len = (unsigned short)length;
			}
		}
		cost[pos] = best;
		kind[pos] = pick_kind;
		choice_len[pos] = pick_len;
	}

	BitWriter w;
	memset(&w, 0, sizeof(w));
	size_t pos = 0;
	while (pos < data_size)
	{
		if (kind[pos] == 1)
		{
			bw_put_bit(&w, 1);
			bw_put_byte(&w, data[pos]);
			pos++;
			continue;
		}

		int disp = 0;
		size_t window = kind[pos] == 2 ? 256 : 0x2000;
		if (!find_disp(data, pos, choice_len[pos], window, &disp))
		{
			free(w.out);
			free(cost);
			free(kind);
			free(choice_len);
			free(best256);
			free(best8k);
			return NULL;
		}

		if (kind[pos] == 2)
		{
			unsigned int code = (unsigned int)choice_len[pos] - 2;
			bw_put_bit(&w, 0);
			bw_put_bit(&w, 0);
			bw_put_bit(&w, (code >> 1) & 1);
			bw_put_bit(&w, code & 1);
			bw_put_byte(&w, (unsigned char)(disp & 0xFF));
		}
		else
		{
			unsigned int offset = (unsigned int)(disp + 0x2000);
			bw_put_bit(&w, 0);
			bw_put_bit(&w, 1);
			bw_put_byte(&w, (unsigned char)(offset & 0xFF));
			if (choice_len[pos] <= 9)
			{
				bw_put_byte(&w, (unsigned char)(((offset >> 5) & 0xF8) | (choice_len[pos] - 2)));
			}
			else
			{
				bw_put_byte(&w, (unsigned char)((offset >> 5) & 0xF8));
				bw_put_byte(&w, (unsigned char)(choice_len[pos] - 1));
			}
		}
		pos += choice_len[pos];
	}

	bw_put_bit(&w, 0);
	bw_put_bit(&w, 1);
	bw_put_byte(&w, 0);
	bw_put_byte(&w, 0);
	bw_put_byte(&w, 0);
	if (w.have_desc)
		bw_flush_desc(&w);

	free(cost);
	free(kind);
	free(choice_len);
	free(best256);
	free(best8k);

	if (compressed_size)
		*compressed_size = w.size;
	return w.out;
}
