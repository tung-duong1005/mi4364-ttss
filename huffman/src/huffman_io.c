#include "huffman.h"
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BYTE_VALUES 256
#define BLOCK_SIZE 8192

typedef struct {
    FILE *file;
    uint8_t bit_buffer;
    int bit_count;
} BitWriter;

typedef struct {
    FILE *file;
    uint8_t bit_buffer;
    int bit_count;
} BitReader;

typedef struct {
    size_t bit_start;
    size_t bit_end;
    size_t output_start;
    size_t output_size;
} DecodeBlock;

// ============================================================================
// 1. ĐỌC FILE VÀ XỬ LÝ HEADER LITTLE-ENDIAN
// ============================================================================

static bool read_file_data(FILE *file, uint8_t **data, size_t *size) {
    uint8_t block[BLOCK_SIZE];
    size_t capacity = 0;
    size_t count;

    while ((count = fread(block, 1, sizeof(block), file)) > 0) {
        if (count > SIZE_MAX - *size) return false;
        size_t required = *size + count;

        if (required > capacity) {
            size_t new_capacity = capacity <= SIZE_MAX / 2 ? capacity * 2 : required;
            if (new_capacity < required) new_capacity = required;

            uint8_t *new_data = realloc(*data, new_capacity);
            if (!new_data) return false;
            *data = new_data;
            capacity = new_capacity;
        }

        memcpy(*data + *size, block, count);
        *size = required;
    }

    return !ferror(file);
}

static bool write_u64_le(FILE *file, uint64_t value) {
    uint8_t bytes[8];

    for (size_t i = 0; i < sizeof(bytes); i++) {
        bytes[i] = (uint8_t)(value >> (8 * i));
    }
    return fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
}

static bool read_u64_le(FILE *file, uint64_t *value) {
    uint8_t bytes[8];
    if (fread(bytes, 1, sizeof(bytes), file) != sizeof(bytes)) return false;

    *value = 0;
    for (size_t i = 0; i < sizeof(bytes); i++) {
        *value |= (uint64_t)bytes[i] << (8 * i);
    }
    return true;
}

static bool write_header(FILE *file, uint64_t size, const uint64_t freq[BYTE_VALUES]) {
    if (!write_u64_le(file, size)) return false;

    for (size_t i = 0; i < BYTE_VALUES; i++) {
        if (!write_u64_le(file, freq[i])) return false;
    }
    return true;
}

static bool read_header(FILE *file, uint64_t *size, uint64_t freq[BYTE_VALUES]) {
    if (!read_u64_le(file, size)) return false;

    uint64_t remaining = *size;
    for (size_t i = 0; i < BYTE_VALUES; i++) {
        if (!read_u64_le(file, &freq[i]) || freq[i] > remaining) return false;
        remaining -= freq[i];
    }
    return remaining == 0;
}

// ============================================================================
// 2. GHI VÀ ĐỌC LUỒNG BIT (MSB TRƯỚC)
// ============================================================================

static bool write_bit(BitWriter *writer, uint8_t bit) {
    writer->bit_buffer |= (uint8_t)(bit << (7 - writer->bit_count));
    writer->bit_count++;

    if (writer->bit_count == 8) {
        if (fputc(writer->bit_buffer, writer->file) == EOF) return false;
        writer->bit_buffer = 0;
        writer->bit_count = 0;
    }
    return true;
}

static int read_bit(BitReader *reader) {
    if (reader->bit_count == 0) {
        int byte = fgetc(reader->file);
        if (byte == EOF) return -1;
        reader->bit_buffer = (uint8_t)byte;
        reader->bit_count = 8;
    }

    reader->bit_count--;
    return (reader->bit_buffer >> reader->bit_count) & 1;
}

static bool write_payload(FILE *file, const uint8_t *data, size_t size,
                          const HuffmanCode codes[BYTE_VALUES]) {
    BitWriter writer = {.file = file};

    for (size_t i = 0; i < size; i++) {
        const HuffmanCode *code = &codes[data[i]];
        if (code->length == 0 || code->length > 255) return false;

        for (uint16_t j = 0; j < code->length; j++) {
            if (!write_bit(&writer, code->bits[j])) return false;
        }
    }

    // Các bit chưa dùng ở cuối byte đã được đặt bằng 0.
    return writer.bit_count == 0 || fputc(writer.bit_buffer, file) != EOF;
}

static bool read_payload(FILE *file, const HuffmanNode *root, uint8_t *data,
                         size_t size, uint64_t freq[BYTE_VALUES]) {
    BitReader reader = {.file = file};

    for (size_t i = 0; i < size; i++) {
        const HuffmanNode *node = root;
        while (node->left || node->right) {
            int bit = read_bit(&reader);
            if (bit < 0) return false;
            node = bit == 0 ? node->left : node->right;
            if (!node) return false;
        }

        if (freq[node->symbol] == 0) return false;
        freq[node->symbol]--;
        data[i] = node->symbol;
    }

    unsigned int padding_mask = (1u << reader.bit_count) - 1u;
    return (reader.bit_buffer & padding_mask) == 0
        && fgetc(file) == EOF && !ferror(file);
}

// ============================================================================
// 3. XÁC ĐỊNH RANH GIỚI VÀ GIẢI MÃ CÁC KHỐI VỚI OPENMP
// ============================================================================

static bool read_buffer_symbol(const uint8_t *payload, size_t bit_limit,
                               size_t *position, const HuffmanNode *root,
                               uint8_t *symbol) {
    const HuffmanNode *node = root;
    while (node->left || node->right) {
        if (*position >= bit_limit) return false;
        size_t bit_index = (*position)++;
        unsigned int bit = (payload[bit_index / 8] >> (7 - bit_index % 8)) & 1u;
        node = bit == 0 ? node->left : node->right;
        if (!node) return false;
    }

    *symbol = node->symbol;
    return true;
}

/**
 * @brief Quét luồng bit để tìm ranh giới mã tại các vị trí chia đầu ra.
 *
 * Mỗi khối bắt đầu từ gốc cây. Đồng thời đối chiếu tần suất đã giải mã
 * với header và kiểm tra phần đệm cuối luồng bit.
 */
static bool index_payload(const uint8_t *payload, size_t payload_size,
                          const HuffmanNode *root, size_t output_size,
                          uint64_t freq[BYTE_VALUES], DecodeBlock *blocks,
                          int block_count) {
    size_t bit_limit = payload_size * 8;
    size_t position = 0;
    size_t output_start = 0;
    size_t block_size = output_size / (size_t)block_count;
    size_t extra = output_size % (size_t)block_count;

    for (int i = 0; i < block_count; i++) {
        DecodeBlock *block = &blocks[i];
        block->bit_start = position;
        block->output_start = output_start;
        block->output_size = block_size + ((size_t)i < extra);

        for (size_t j = 0; j < block->output_size; j++) {
            uint8_t symbol;
            if (!read_buffer_symbol(payload, bit_limit, &position, root, &symbol)
                || freq[symbol] == 0) return false;
            freq[symbol]--;
        }

        block->bit_end = position;
        output_start += block->output_size;
    }

    // Chỉ byte cuối được có bit đệm và các bit này phải bằng 0.
    size_t padding = bit_limit - position;
    if (padding > 7) return false;
    unsigned int mask = (1u << padding) - 1u;
    return padding == 0 || (payload[position / 8] & mask) == 0;
}

static bool read_payload_omp(FILE *file, const HuffmanNode *root, uint8_t *data,
                             size_t size, uint64_t freq[BYTE_VALUES], int num_threads) {
    if (size == 0) return read_payload(file, root, data, size, freq);

    uint8_t *payload = NULL;
    size_t payload_size = 0;
    if (!read_file_data(file, &payload, &payload_size) || payload_size > SIZE_MAX / 8) {
        free(payload);
        return false;
    }

    int block_count = num_threads > 0 ? num_threads : omp_get_max_threads();
    if ((size_t)block_count > size) block_count = (int)size;
    DecodeBlock *blocks = calloc((size_t)block_count, sizeof(*blocks));
    bool ok = blocks && index_payload(payload, payload_size, root, size, freq,
                                     blocks, block_count);

    if (ok) {
        #pragma omp parallel for num_threads(block_count) schedule(static) reduction(&&:ok)
        for (int i = 0; i < block_count; i++) {
            const DecodeBlock *block = &blocks[i];
            size_t position = block->bit_start;

            // Các luồng đọc chung payload, nhưng ghi vào những vùng không chồng lấn.
            for (size_t j = 0; j < block->output_size; j++) {
                uint8_t *destination = &data[block->output_start + j];
                if (!read_buffer_symbol(payload, block->bit_end, &position, root, destination)) {
                    ok = false;
                    break;
                }
            }
            if (position != block->bit_end) ok = false;
        }
    }

    free(blocks);
    free(payload);
    return ok;
}

// ============================================================================
// 4. NÉN VÀ GIẢI NÉN FILE HUFFMAN
// ============================================================================

/**
 * @brief Nén file nhị phân theo định dạng Huffman đã thống nhất.
 *
 * @param[in] input_path  Đường dẫn file gốc.
 * @param[in] output_path Đường dẫn file nén.
 * @param[in] mode        "seq" để đếm tuần tự hoặc "omp" để đếm bằng OpenMP.
 * @param[in] num_threads Số luồng chuyển cho hàm đếm OpenMP.
 * @return true nếu nén và ghi file thành công, false nếu có lỗi.
 */
bool compress_file(const char *input_path, const char *output_path,
                   const char *mode, int num_threads) {
    if (!input_path || !output_path || !mode) return false;
    if (strcmp(input_path, output_path) == 0) return false;

    bool use_omp = strcmp(mode, "omp") == 0;
    if (!use_omp && strcmp(mode, "seq") != 0) return false;

    FILE *input = fopen(input_path, "rb");
    if (!input) return false;

    uint8_t *data = NULL;
    size_t size = 0;
    bool ok = read_file_data(input, &data, &size);
    if (fclose(input) != 0) ok = false;
    if (!ok) {
        free(data);
        return false;
    }

    uint64_t freq[BYTE_VALUES] = {0};
    if (use_omp) {
        count_freq_omp(data, size, freq, num_threads);
    }
    else {
        count_freq_seq(data, size, freq);
    }

    HuffmanCode codes[BYTE_VALUES] = {0};
    if (size > 0) {
        HuffmanNode *root = build_huffman_tree(freq);
        if (!root) {
            free(data);
            return false;
        }
        generate_codes(root, codes);
        free_huffman_tree(root);
    }

    FILE *output = fopen(output_path, "wb");
    ok = output != NULL;
    if (output) {
        ok = write_header(output, (uint64_t)size, freq)
            && write_payload(output, data, size, codes);
        if (fclose(output) != 0) ok = false;
    }

    free(data);
    return ok;
}

static bool decompress_with_mode(const char *input_path, const char *output_path,
                                 bool use_omp, int num_threads) {
    if (!input_path || !output_path) return false;
    if (strcmp(input_path, output_path) == 0) return false;

    FILE *input = fopen(input_path, "rb");
    if (!input) return false;

    uint64_t original_size;
    uint64_t freq[BYTE_VALUES];
    if (!read_header(input, &original_size, freq) || original_size > SIZE_MAX) {
        fclose(input);
        return false;
    }

    size_t size = (size_t)original_size;
    uint8_t *data = NULL;
    HuffmanNode *root = NULL;

    if (size > 0) {
        data = malloc(size);
        if (data) root = build_huffman_tree(freq);
    }

    bool ok = size == 0 || root != NULL;
    if (ok) {
        ok = use_omp ? read_payload_omp(input, root, data, size, freq, num_threads)
                     : read_payload(input, root, data, size, freq);
    }
    if (root) free_huffman_tree(root);
    if (fclose(input) != 0) ok = false;

    if (ok) {
        FILE *output = fopen(output_path, "wb");
        ok = output != NULL;
        if (output) {
            ok = size == 0 || fwrite(data, 1, size, output) == size;
            if (fclose(output) != 0) ok = false;
        }
    }

    free(data);
    return ok;
}

/**
 * @brief Giải nén file Huffman tuần tự bằng cây dựng từ header.
 */
bool decompress_file(const char *input_path, const char *output_path) {
    return decompress_with_mode(input_path, output_path, false, 0);
}

/**
 * @brief Giải nén file Huffman bằng các khối giải mã độc lập với OpenMP.
 *
 * @param[in] input_path   Đường dẫn file nén.
 * @param[in] output_path  Đường dẫn file khôi phục.
 * @param[in] num_threads  Số luồng yêu cầu. Giá trị không dương dùng mặc định OpenMP.
 * @return true nếu giải nén và ghi file thành công, false nếu có lỗi.
 */
bool decompress_file_omp(const char *input_path, const char *output_path, int num_threads) {
    return decompress_with_mode(input_path, output_path, true, num_threads);
}
