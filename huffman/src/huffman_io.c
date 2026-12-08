#include "huffman.h"
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BYTE_VALUES 256
#define IO_BUFFER_SIZE 65536u
#define DEFAULT_CHUNK_RAW_SIZE 65536u  // 64 KiB dữ liệu gốc mỗi khối (độc lập số luồng)

typedef struct {
    size_t raw_start;
    size_t raw_size;
    uint64_t bit_length;
    size_t byte_offset;
    size_t byte_size;
} ChunkMeta;

// ============================================================================
// 1. ĐỌC FILE VÀ XỬ LÝ HEADER LITTLE-ENDIAN
// ============================================================================

static bool read_file_data(FILE *file, uint8_t **data, size_t *size) {
    uint8_t *block = malloc(IO_BUFFER_SIZE);
    if (!block) return false;

    size_t capacity = 0;
    size_t count;
    bool ok = true;

    while ((count = fread(block, 1, IO_BUFFER_SIZE, file)) > 0) {
        if (count > SIZE_MAX - *size) {
            ok = false;
            break;
        }
        size_t required = *size + count;

        if (required > capacity) {
            size_t new_capacity = capacity <= SIZE_MAX / 2 ? capacity * 2 : required;
            if (new_capacity < required) new_capacity = required;

            uint8_t *new_data = realloc(*data, new_capacity);
            if (!new_data) {
                ok = false;
                break;
            }
            *data = new_data;
            capacity = new_capacity;
        }

        memcpy(*data + *size, block, count);
        *size = required;
    }

    free(block);
    return ok && !ferror(file);
}

static bool write_u32_le(FILE *file, uint32_t value) {
    uint8_t bytes[4];
    for (size_t i = 0; i < sizeof(bytes); i++) {
        bytes[i] = (uint8_t)(value >> (8 * i));
    }
    return fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
}

static bool read_u32_le(FILE *file, uint32_t *value) {
    uint8_t bytes[4];
    if (fread(bytes, 1, sizeof(bytes), file) != sizeof(bytes)) return false;

    *value = 0;
    for (size_t i = 0; i < sizeof(bytes); i++) {
        *value |= (uint32_t)bytes[i] << (8 * i);
    }
    return true;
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

static bool write_header(FILE *file, uint64_t size, const uint64_t freq[BYTE_VALUES],
                         uint32_t block_raw_size, uint32_t block_count,
                         const ChunkMeta *chunks) {
    if (!write_u64_le(file, size)) return false;
    for (size_t i = 0; i < BYTE_VALUES; i++) {
        if (!write_u64_le(file, freq[i])) return false;
    }
    if (!write_u32_le(file, block_raw_size)) return false;
    if (!write_u32_le(file, block_count)) return false;

    for (uint32_t i = 0; i < block_count; i++) {
        if (!write_u64_le(file, chunks[i].bit_length)) return false;
    }
    return true;
}

static bool read_header(FILE *file, uint64_t *size, uint64_t freq[BYTE_VALUES],
                        ChunkMeta **chunks_out, size_t *block_count_out,
                        size_t *payload_bytes_out) {
    *chunks_out = NULL;
    *block_count_out = 0;
    *payload_bytes_out = 0;

    if (!read_u64_le(file, size)) return false;

    uint64_t remaining = *size;
    for (size_t i = 0; i < BYTE_VALUES; i++) {
        if (!read_u64_le(file, &freq[i]) || freq[i] > remaining) return false;
        remaining -= freq[i];
    }
    if (remaining != 0) return false;

    uint32_t block_raw_size = 0;
    uint32_t block_count = 0;
    if (!read_u32_le(file, &block_raw_size) || !read_u32_le(file, &block_count)) {
        return false;
    }

    if (*size == 0) {
        return block_raw_size == 0 && block_count == 0;
    }

    if (*size > SIZE_MAX || block_raw_size == 0) return false;

    uint64_t expected_blocks = (*size - 1u) / (uint64_t)block_raw_size + 1u;
    if (expected_blocks > UINT32_MAX || block_count != (uint32_t)expected_blocks) {
        return false;
    }

    ChunkMeta *chunks = calloc((size_t)block_count, sizeof(*chunks));
    if (!chunks) return false;

    size_t raw_start = 0;
    size_t total_size = (size_t)*size;
    size_t total_payload_bytes = 0;

    for (size_t i = 0; i < (size_t)block_count; i++) {
        uint64_t bit_len = 0;
        if (!read_u64_le(file, &bit_len)) {
            free(chunks);
            return false;
        }

        size_t rem_raw = total_size - raw_start;
        size_t raw_sz = rem_raw < (size_t)block_raw_size ? rem_raw : (size_t)block_raw_size;

        // Mỗi ký hiệu có độ dài mã trong đoạn [1..255] bit.
        if (bit_len < (uint64_t)raw_sz || bit_len > (uint64_t)raw_sz * 255u) {
            free(chunks);
            return false;
        }

        uint64_t byte_sz_u64 = (bit_len - 1u) / 8u + 1u;
        if (byte_sz_u64 > SIZE_MAX || (size_t)byte_sz_u64 > SIZE_MAX - total_payload_bytes) {
            free(chunks);
            return false;
        }

        chunks[i].raw_start = raw_start;
        chunks[i].raw_size = raw_sz;
        chunks[i].bit_length = bit_len;
        chunks[i].byte_offset = total_payload_bytes;
        chunks[i].byte_size = (size_t)byte_sz_u64;

        raw_start += raw_sz;
        total_payload_bytes += (size_t)byte_sz_u64;
    }

    *chunks_out = chunks;
    *block_count_out = (size_t)block_count;
    *payload_bytes_out = total_payload_bytes;
    return true;
}

static bool read_exact_payload(FILE *file, size_t payload_bytes, uint8_t **payload_out) {
    *payload_out = NULL;
    if (payload_bytes == 0) {
        return fgetc(file) == EOF && !ferror(file);
    }

    uint8_t *payload = malloc(payload_bytes);
    if (!payload) return false;

    size_t read_total = 0;
    while (read_total < payload_bytes) {
        size_t n = fread(payload + read_total, 1, payload_bytes - read_total, file);
        if (n == 0) {
            free(payload);
            return false;
        }
        read_total += n;
    }

    // Từ chối tệp nén nếu còn dư byte rác ở cuối.
    if (fgetc(file) != EOF || ferror(file)) {
        free(payload);
        return false;
    }

    *payload_out = payload;
    return true;
}

// ============================================================================
// 2. MÃ HÓA THEO KHỐI TRÊN RAM (TUẦN TỰ & SONG SONG PREFIX-SUM)
// ============================================================================

static bool measure_chunk_bits(const uint8_t *data, size_t raw_size,
                               const HuffmanCode codes[BYTE_VALUES],
                               uint64_t *bit_length_out) {
    uint64_t bits = 0;
    for (size_t i = 0; i < raw_size; i++) {
        uint16_t len = codes[data[i]].length;
        if (len == 0 || len > 255) return false;
        bits += len;
    }
    *bit_length_out = bits;
    return true;
}

static void encode_chunk(const uint8_t *src, size_t raw_size,
                         const HuffmanCode codes[BYTE_VALUES],
                         uint8_t *dst) {
    uint8_t bit_buffer = 0;
    int bit_count = 0;
    size_t out_idx = 0;

    for (size_t i = 0; i < raw_size; i++) {
        const HuffmanCode *code = &codes[src[i]];
        for (uint16_t j = 0; j < code->length; j++) {
            bit_buffer |= (uint8_t)(code->bits[j] << (7 - bit_count));
            bit_count++;
            if (bit_count == 8) {
                dst[out_idx++] = bit_buffer;
                bit_buffer = 0;
                bit_count = 0;
            }
        }
    }

    // Các bit thấp chưa dùng ở byte cuối của mỗi khối được đệm bằng 0.
    if (bit_count > 0) {
        dst[out_idx] = bit_buffer;
    }
}

static bool build_encoded_payload(const uint8_t *data, size_t size,
                                  const HuffmanCode codes[BYTE_VALUES],
                                  bool use_omp, int num_threads,
                                  ChunkMeta **chunks_out, uint32_t *block_count_out,
                                  uint8_t **payload_out, size_t *payload_bytes_out) {
    *chunks_out = NULL;
    *block_count_out = 0;
    *payload_out = NULL;
    *payload_bytes_out = 0;

    if (size == 0) return true;

    uint64_t count_u64 = ((uint64_t)size - 1u) / DEFAULT_CHUNK_RAW_SIZE + 1u;
    if (count_u64 > UINT32_MAX) return false;
    size_t block_count = (size_t)count_u64;

    ChunkMeta *chunks = calloc(block_count, sizeof(*chunks));
    if (!chunks) return false;

    for (size_t i = 0; i < block_count; i++) {
        size_t start = i * (size_t)DEFAULT_CHUNK_RAW_SIZE;
        size_t rem = size - start;
        chunks[i].raw_start = start;
        chunks[i].raw_size = rem < DEFAULT_CHUNK_RAW_SIZE ? rem : DEFAULT_CHUNK_RAW_SIZE;
    }

    int threads = 1;
    if (use_omp && block_count > 1) {
        threads = num_threads > 0 ? num_threads : omp_get_max_threads();
        if ((size_t)threads > block_count) threads = (int)block_count;
    }

    // Bước 1: Đếm số bit chính xác của từng khối.
    bool ok = true;
    if (threads > 1) {
        #pragma omp parallel for num_threads(threads) schedule(guided) reduction(&&:ok)
        for (size_t i = 0; i < block_count; i++) {
            if (!measure_chunk_bits(data + chunks[i].raw_start, chunks[i].raw_size,
                                    codes, &chunks[i].bit_length)) {
                ok = false;
            }
        }
    }
    else {
        for (size_t i = 0; i < block_count; i++) {
            if (!measure_chunk_bits(data + chunks[i].raw_start, chunks[i].raw_size,
                                    codes, &chunks[i].bit_length)) {
                ok = false;
                break;
            }
        }
    }

    if (!ok) {
        free(chunks);
        return false;
    }

    // Bước 2: Prefix-Sum tính vị trí byte bắt đầu (căn biên byte, không xung đột ghi).
    size_t total_payload_bytes = 0;
    for (size_t i = 0; i < block_count; i++) {
        uint64_t byte_sz_u64 = (chunks[i].bit_length - 1u) / 8u + 1u;
        if (byte_sz_u64 > SIZE_MAX || (size_t)byte_sz_u64 > SIZE_MAX - total_payload_bytes) {
            free(chunks);
            return false;
        }
        chunks[i].byte_offset = total_payload_bytes;
        chunks[i].byte_size = (size_t)byte_sz_u64;
        total_payload_bytes += (size_t)byte_sz_u64;
    }

    uint8_t *payload = malloc(total_payload_bytes);
    if (!payload) {
        free(chunks);
        return false;
    }

    // Bước 3: Mã hóa từng khối vào vùng byte tách biệt trong payload.
    if (threads > 1) {
        #pragma omp parallel for num_threads(threads) schedule(guided)
        for (size_t i = 0; i < block_count; i++) {
            encode_chunk(data + chunks[i].raw_start, chunks[i].raw_size,
                         codes, payload + chunks[i].byte_offset);
        }
    }
    else {
        for (size_t i = 0; i < block_count; i++) {
            encode_chunk(data + chunks[i].raw_start, chunks[i].raw_size,
                         codes, payload + chunks[i].byte_offset);
        }
    }

    *chunks_out = chunks;
    *block_count_out = (uint32_t)block_count;
    *payload_out = payload;
    *payload_bytes_out = total_payload_bytes;
    return true;
}

// ============================================================================
// 3. GIẢI MÃ 1 LƯỢT TRÊN RAM (TUẦN TỰ & SONG SONG OPENMP)
// ============================================================================

static bool decode_chunk(const uint8_t *src, const ChunkMeta *chunk,
                         const HuffmanNode *root, uint8_t *dst,
                         uint64_t local_freq[BYTE_VALUES]) {
    size_t byte_pos = 0;
    uint64_t bit_pos = 0;
    uint8_t cur_byte = 0;
    int bits_left = 0;

    for (size_t j = 0; j < chunk->raw_size; j++) {
        const HuffmanNode *node = root;
        while (node->left || node->right) {
            if (bit_pos >= chunk->bit_length) return false;
            if (bits_left == 0) {
                if (byte_pos >= chunk->byte_size) return false;
                cur_byte = src[byte_pos++];
                bits_left = 8;
            }
            bits_left--;
            bit_pos++;
            unsigned int bit = (cur_byte >> bits_left) & 1u;
            node = bit == 0 ? node->left : node->right;
            if (!node) return false;
        }

        uint8_t sym = node->symbol;
        dst[j] = sym;
        local_freq[sym]++;
    }

    if (bit_pos != chunk->bit_length || byte_pos != chunk->byte_size) {
        return false;
    }

    // Mọi bit đệm chưa dùng ở byte cuối của từng khối phải bằng 0.
    if (bits_left > 0) {
        unsigned int padding_mask = (1u << bits_left) - 1u;
        if ((cur_byte & padding_mask) != 0) return false;
    }
    return true;
}

static bool decode_payload(const uint8_t *payload, const ChunkMeta *chunks,
                           size_t block_count, const HuffmanNode *root,
                           uint8_t *data, const uint64_t expected_freq[BYTE_VALUES],
                           bool use_omp, int num_threads) {
    if (block_count == 0) return true;

    int threads = 1;
    if (use_omp && block_count > 1) {
        threads = num_threads > 0 ? num_threads : omp_get_max_threads();
        if ((size_t)threads > block_count) threads = (int)block_count;
    }

    uint64_t decoded_freq[BYTE_VALUES] = {0};
    bool ok = true;

    if (threads > 1) {
        #pragma omp parallel num_threads(threads)
        {
            uint64_t local_freq[BYTE_VALUES] = {0};
            bool local_ok = true;

            // Đọc trực tiếp từng khối qua bảng offset Header (1 lượt duy nhất).
            #pragma omp for schedule(guided) nowait
            for (size_t i = 0; i < block_count; i++) {
                if (!local_ok) continue;
                const ChunkMeta *chunk = &chunks[i];
                if (!decode_chunk(payload + chunk->byte_offset, chunk, root,
                                  data + chunk->raw_start, local_freq)) {
                    local_ok = false;
                }
            }

            #pragma omp critical
            {
                if (!local_ok) {
                    ok = false;
                }
                else if (ok) {
                    for (size_t c = 0; c < BYTE_VALUES; c++) {
                        decoded_freq[c] += local_freq[c];
                    }
                }
            }
        }
    }
    else {
        for (size_t i = 0; i < block_count; i++) {
            const ChunkMeta *chunk = &chunks[i];
            if (!decode_chunk(payload + chunk->byte_offset, chunk, root,
                              data + chunk->raw_start, decoded_freq)) {
                ok = false;
                break;
            }
        }
    }

    return ok && memcmp(decoded_freq, expected_freq, sizeof(decoded_freq)) == 0;
}

// ============================================================================
// 4. NÉN VÀ GIẢI NÉN FILE HUFFMAN
// ============================================================================

/**
 * @brief Nén file nhị phân theo định dạng Huffman phân khối có bảng độ dài bit.
 *
 * Hai chế độ "seq" và "omp" cùng chia dữ liệu theo khối cố định 64 KiB nên luôn
 * tạo ra file nén giống nhau từng byte (độc lập số luồng).
 *
 * @param[in] input_path  Đường dẫn file gốc.
 * @param[in] output_path Đường dẫn file nén.
 * @param[in] mode        "seq" (tuần tự) hoặc "omp" (OpenMP đếm tần suất + mã hóa Prefix-Sum).
 * @param[in] num_threads Số luồng OpenMP (<= 0 dùng mặc định hệ thống).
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

    ChunkMeta *chunks = NULL;
    uint32_t block_count = 0;
    uint8_t *payload = NULL;
    size_t payload_bytes = 0;
    uint32_t block_raw_size = size > 0 ? DEFAULT_CHUNK_RAW_SIZE : 0u;

    ok = build_encoded_payload(data, size, codes, use_omp, num_threads,
                               &chunks, &block_count, &payload, &payload_bytes);
    free(data);
    if (!ok) return false;

    FILE *output = fopen(output_path, "wb");
    ok = output != NULL;
    if (output) {
        ok = write_header(output, (uint64_t)size, freq, block_raw_size, block_count, chunks)
            && (payload_bytes == 0 || fwrite(payload, 1, payload_bytes, output) == payload_bytes);
        if (fclose(output) != 0) ok = false;
    }

    free(payload);
    free(chunks);
    return ok;
}

static bool decompress_with_mode(const char *input_path, const char *output_path,
                                 bool use_omp, int num_threads) {
    if (!input_path || !output_path) return false;
    if (strcmp(input_path, output_path) == 0) return false;

    FILE *input = fopen(input_path, "rb");
    if (!input) return false;

    uint64_t original_size = 0;
    uint64_t freq[BYTE_VALUES] = {0};
    ChunkMeta *chunks = NULL;
    size_t block_count = 0;
    size_t payload_bytes = 0;

    bool ok = read_header(input, &original_size, freq, &chunks, &block_count, &payload_bytes);
    uint8_t *payload = NULL;
    if (ok) {
        ok = read_exact_payload(input, payload_bytes, &payload);
    }
    if (fclose(input) != 0) ok = false;

    size_t size = (size_t)original_size;
    uint8_t *data = NULL;
    HuffmanNode *root = NULL;
    if (ok && size > 0) {
        data = malloc(size);
        if (data) root = build_huffman_tree(freq);
        if (!data || !root) ok = false;
    }

    if (ok && size > 0) {
        ok = decode_payload(payload, chunks, block_count, root, data, freq,
                            use_omp, num_threads);
    }

    free_huffman_tree(root);
    free(payload);
    free(chunks);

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
 * @brief Giải nén file Huffman tuần tự 1 lượt trên RAM bằng bảng khối từ Header.
 */
bool decompress_file(const char *input_path, const char *output_path) {
    return decompress_with_mode(input_path, output_path, false, 0);
}

/**
 * @brief Giải nén file Huffman song song 1 lượt bằng OpenMP dựa trên bảng khối trong Header.
 *
 * @param[in] input_path   Đường dẫn file nén.
 * @param[in] output_path  Đường dẫn file khôi phục.
 * @param[in] num_threads  Số luồng yêu cầu (<= 0 dùng mặc định OpenMP).
 * @return true nếu giải nén và ghi file thành công, false nếu có lỗi.
 */
bool decompress_file_omp(const char *input_path, const char *output_path, int num_threads) {
    return decompress_with_mode(input_path, output_path, true, num_threads);
}
