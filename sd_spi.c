/**
 * @file sd_spi.c
 * @brief SD-карта по SPI1 (shared bus с TFT), CS карты на PB10.
 */

#include "sd_spi.h"

#include "app_config.h"
#include "itm_trace.h"
#include "spi_common.h"
#include "timebase.h"

#define SD_CMD0                0U
#define SD_CMD8                8U
#define SD_CMD9                9U
#define SD_CMD16               16U
#define SD_CMD17               17U
#define SD_CMD24               24U
#define SD_CMD55               55U
#define SD_CMD58               58U
#define SD_ACMD41              41U

#define SD_TOKEN_DATA_START    0xFEU
#define SD_BLOCK_SIZE          512U

#define SD_SPI_TIMEOUT_LOOPS   APP_TFT_SPI_TIMEOUT_LOOPS

typedef enum {
    FAT_NONE = 0,
    FAT16 = 16,
    FAT32 = 32
} fat_type_t;

typedef struct {
    bool initialized;
    bool high_capacity;
    uint32_t part_lba;
    fat_type_t fat_type;
    uint32_t fat_start_lba;
    uint32_t fat_size_sectors;
    uint8_t fats_count;
    uint8_t sectors_per_cluster;
    uint32_t data_start_lba;
    uint32_t root_dir_lba;
    uint32_t root_dir_sectors;
    uint32_t root_cluster;
} sd_ctx_t;

static sd_ctx_t g_sd = {0};
static uint8_t g_sector[SD_BLOCK_SIZE];

static void tft_cs_set(bool high)
{
    spi_common_set_tft_cs(high);
}

static void sd_cs_set(bool high)
{
    spi_common_set_sd_cs(high);
}

static uint8_t spi1_xfer_u8(uint8_t tx)
{
    uint8_t rx = 0xFFU;
    if (!spi_common_xfer_u8(tx, SD_SPI_TIMEOUT_LOOPS, &rx)) {
        return 0xFFU;
    }
    return rx;
}

static void spi1_set_baud_bits(uint32_t br_bits)
{
    spi_common_set_baud_bits(br_bits);
}

static void spi1_ensure_master_mode0(void)
{
    spi_common_init_bus_pins();
    spi_common_init_tft_cs_pin();
    spi_common_init_sd_cs_pin();
    tft_cs_set(true);
    sd_cs_set(true);
    spi_common_enable_spi1_master_mode0();
    spi1_set_baud_bits(0x7U); /* div256 для SD init */
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8U);
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8U)
        | ((uint32_t)p[2] << 16U)
        | ((uint32_t)p[3] << 24U);
}

static bool sd_wait_ready(uint32_t loops)
{
    while (loops-- > 0U) {
        if (spi1_xfer_u8(0xFFU) == 0xFFU) {
            return true;
        }
    }
    return false;
}

static uint8_t sd_send_cmd(uint8_t cmd, uint32_t arg, uint8_t crc)
{
    uint8_t r1 = 0xFFU;
    uint32_t i;

    sd_cs_set(true);
    spi1_xfer_u8(0xFFU);
    sd_cs_set(false);

    if (!sd_wait_ready(50000U)) {
        sd_cs_set(true);
        return 0xFFU;
    }

    spi1_xfer_u8((uint8_t)(0x40U | cmd));
    spi1_xfer_u8((uint8_t)(arg >> 24U));
    spi1_xfer_u8((uint8_t)(arg >> 16U));
    spi1_xfer_u8((uint8_t)(arg >> 8U));
    spi1_xfer_u8((uint8_t)arg);
    spi1_xfer_u8(crc);

    for (i = 0U; i < 10U; i++) {
        r1 = spi1_xfer_u8(0xFFU);
        if ((r1 & 0x80U) == 0U) {
            break;
        }
    }

    return r1;
}

static void sd_end_cmd(void)
{
    sd_cs_set(true);
    spi1_xfer_u8(0xFFU);
}

static bool sd_read_block(uint32_t lba, uint8_t *dst)
{
    uint32_t timeout;
    uint16_t i;
    uint32_t arg = g_sd.high_capacity ? lba : (lba * SD_BLOCK_SIZE);
    uint8_t r1 = sd_send_cmd(SD_CMD17, arg, 0x01U);

    if (r1 != 0x00U) {
        sd_end_cmd();
        return false;
    }

    timeout = 200000U;
    while (timeout-- > 0U) {
        uint8_t t = spi1_xfer_u8(0xFFU);
        if (t == SD_TOKEN_DATA_START) {
            for (i = 0U; i < SD_BLOCK_SIZE; i++) {
                dst[i] = spi1_xfer_u8(0xFFU);
            }
            (void)spi1_xfer_u8(0xFFU);
            (void)spi1_xfer_u8(0xFFU);
            sd_end_cmd();
            return true;
        }
    }

    sd_end_cmd();
    return false;
}

static bool sd_write_block(uint32_t lba, const uint8_t *src)
{
    uint32_t arg = g_sd.high_capacity ? lba : (lba * SD_BLOCK_SIZE);
    uint8_t r1 = sd_send_cmd(SD_CMD24, arg, 0x01U);
    uint16_t i;
    uint8_t resp;

    if (r1 != 0x00U) {
        sd_end_cmd();
        return false;
    }

    spi1_xfer_u8(0xFFU);
    spi1_xfer_u8(SD_TOKEN_DATA_START);
    for (i = 0U; i < SD_BLOCK_SIZE; i++) {
        spi1_xfer_u8(src[i]);
    }
    spi1_xfer_u8(0xFFU);
    spi1_xfer_u8(0xFFU);

    resp = spi1_xfer_u8(0xFFU);
    if ((resp & 0x1FU) != 0x05U) {
        sd_end_cmd();
        return false;
    }
    if (!sd_wait_ready(200000U)) {
        sd_end_cmd();
        return false;
    }

    sd_end_cmd();
    return true;
}

static bool fat_parse_boot_sector(uint32_t lba)
{
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved;
    uint8_t fats;
    uint16_t root_entry_count;
    uint16_t fat_sz16;
    uint32_t fat_sz32;
    uint32_t total_sectors;
    uint32_t total_data_sectors;
    uint32_t cluster_count;
    uint32_t root_dir_sectors;
    uint32_t fat_size;

    if (!sd_read_block(lba, g_sector)) {
        return false;
    }
    if (g_sector[510] != 0x55U || g_sector[511] != 0xAAU) {
        return false;
    }

    bytes_per_sector = rd16(&g_sector[11]);
    sectors_per_cluster = g_sector[13];
    reserved = rd16(&g_sector[14]);
    fats = g_sector[16];
    root_entry_count = rd16(&g_sector[17]);
    total_sectors = rd16(&g_sector[19]);
    if (total_sectors == 0U) {
        total_sectors = rd32(&g_sector[32]);
    }
    fat_sz16 = rd16(&g_sector[22]);
    fat_sz32 = rd32(&g_sector[36]);
    fat_size = (fat_sz16 != 0U) ? fat_sz16 : fat_sz32;

    if (bytes_per_sector != SD_BLOCK_SIZE || sectors_per_cluster == 0U || fats == 0U || fat_size == 0U) {
        return false;
    }

    root_dir_sectors = ((uint32_t)root_entry_count * 32U + (SD_BLOCK_SIZE - 1U)) / SD_BLOCK_SIZE;
    total_data_sectors = total_sectors - ((uint32_t)reserved + (uint32_t)fats * fat_size + root_dir_sectors);
    cluster_count = total_data_sectors / sectors_per_cluster;

    g_sd.fat_start_lba = lba + (uint32_t)reserved;
    g_sd.fat_size_sectors = fat_size;
    g_sd.fats_count = fats;
    g_sd.sectors_per_cluster = sectors_per_cluster;
    g_sd.data_start_lba = lba + (uint32_t)reserved + (uint32_t)fats * fat_size + root_dir_sectors;

    if (cluster_count < 65525U) {
        g_sd.fat_type = FAT16;
        g_sd.root_dir_lba = lba + (uint32_t)reserved + (uint32_t)fats * fat_size;
        g_sd.root_dir_sectors = root_dir_sectors;
        g_sd.root_cluster = 0U;
    } else {
        g_sd.fat_type = FAT32;
        g_sd.root_cluster = rd32(&g_sector[44]);
        if (g_sd.root_cluster < 2U) {
            g_sd.root_cluster = 2U;
        }
        g_sd.root_dir_lba = 0U;
        g_sd.root_dir_sectors = 0U;
    }

    return true;
}

static bool fat_mount(void)
{
    uint32_t mbr_lba = 0U;
    uint32_t part_lba = 0U;

    if (!sd_read_block(mbr_lba, g_sector)) {
        return false;
    }
    if (g_sector[510] != 0x55U || g_sector[511] != 0xAAU) {
        return false;
    }

    /* MBR partition #1, либо superfloppy (boot sector прямо в LBA0). */
    if ((g_sector[446 + 4] != 0U) || (g_sector[446 + 8] != 0U) || (g_sector[446 + 9] != 0U)
        || (g_sector[446 + 10] != 0U) || (g_sector[446 + 11] != 0U)) {
        part_lba = rd32(&g_sector[446 + 8]);
    } else {
        part_lba = 0U;
    }

    g_sd.part_lba = part_lba;
    return fat_parse_boot_sector(part_lba);
}

static uint32_t fat32_cluster_to_lba(uint32_t cluster)
{
    return g_sd.data_start_lba + (cluster - 2U) * g_sd.sectors_per_cluster;
}

static bool fat32_next_cluster(uint32_t cluster, uint32_t *next_cluster)
{
    uint32_t fat_offset = cluster * 4U;
    uint32_t sec = g_sd.fat_start_lba + (fat_offset / SD_BLOCK_SIZE);
    uint16_t off = (uint16_t)(fat_offset % SD_BLOCK_SIZE);
    uint32_t val;

    if (!sd_read_block(sec, g_sector)) {
        return false;
    }

    val = rd32(&g_sector[off]) & 0x0FFFFFFFU;
    *next_cluster = val;
    return true;
}

static void name83_to_cstr(const uint8_t *entry, char *out, uint32_t out_len)
{
    uint32_t i = 0U;
    uint32_t p = 0U;
    bool has_ext = false;

    if (out_len == 0U) {
        return;
    }

    for (i = 0U; i < 8U && p + 1U < out_len; i++) {
        if (entry[i] == ' ') {
            break;
        }
        out[p++] = (char)entry[i];
    }

    for (i = 0U; i < 3U; i++) {
        if (entry[8U + i] != ' ') {
            has_ext = true;
            break;
        }
    }

    if (has_ext && p + 2U < out_len) {
        out[p++] = '.';
        for (i = 0U; i < 3U && p + 1U < out_len; i++) {
            if (entry[8U + i] == ' ') {
                break;
            }
            out[p++] = (char)entry[8U + i];
        }
    }

    out[p] = '\0';
}

static bool entry_is_dot_dir(const char *name)
{
    return (name[0] == '.' && name[1] == '\0') || (name[0] == '.' && name[1] == '.' && name[2] == '\0');
}

static uint32_t entry_first_cluster(const uint8_t *entry)
{
    uint32_t lo = rd16(&entry[26]);
    uint32_t hi = rd16(&entry[20]);
    return (hi << 16U) | lo;
}

static bool fat16_next_cluster(uint32_t cluster, uint32_t *next_cluster)
{
    uint32_t fat_offset = cluster * 2U;
    uint32_t sec = g_sd.fat_start_lba + (fat_offset / SD_BLOCK_SIZE);
    uint16_t off = (uint16_t)(fat_offset % SD_BLOCK_SIZE);
    uint16_t val;

    if (!sd_read_block(sec, g_sector)) {
        return false;
    }

    val = rd16(&g_sector[off]);
    *next_cluster = val;
    return true;
}

static bool fat_next_cluster(uint32_t cluster, uint32_t *next_cluster)
{
    if (g_sd.fat_type == FAT32) {
        return fat32_next_cluster(cluster, next_cluster);
    }
    if (g_sd.fat_type == FAT16) {
        return fat16_next_cluster(cluster, next_cluster);
    }
    return false;
}

static bool fat_is_eoc(uint32_t cluster)
{
    if (g_sd.fat_type == FAT32) {
        return cluster >= 0x0FFFFFF8U;
    }
    if (g_sd.fat_type == FAT16) {
        return cluster >= 0xFFF8U;
    }
    return true;
}

static bool fat_read_sector_cached(uint32_t lba, uint8_t *cache, uint32_t *cached_lba)
{
    if (*cached_lba != lba) {
        if (!sd_read_block(lba, cache)) {
            return false;
        }
        *cached_lba = lba;
    }
    return true;
}

static bool fat_write_sector_all_fats(uint32_t base_fat_lba, uint8_t fats_count, const uint8_t *cache)
{
    uint8_t fi;
    uint32_t lba = base_fat_lba;

    for (fi = 0U; fi < fats_count; fi++) {
        if (!sd_write_block(lba, cache)) {
            return false;
        }
        lba += g_sd.fat_size_sectors;
    }
    return true;
}

static bool fat_get_entry(uint32_t cluster, uint32_t *value)
{
    uint32_t fat_offset;
    uint32_t sec;
    uint16_t off;

    if (g_sd.fat_type == FAT32) {
        fat_offset = cluster * 4U;
        sec = g_sd.fat_start_lba + (fat_offset / SD_BLOCK_SIZE);
        off = (uint16_t)(fat_offset % SD_BLOCK_SIZE);
        if (!sd_read_block(sec, g_sector)) {
            return false;
        }
        *value = rd32(&g_sector[off]) & 0x0FFFFFFFU;
        return true;
    }

    if (g_sd.fat_type == FAT16) {
        fat_offset = cluster * 2U;
        sec = g_sd.fat_start_lba + (fat_offset / SD_BLOCK_SIZE);
        off = (uint16_t)(fat_offset % SD_BLOCK_SIZE);
        if (!sd_read_block(sec, g_sector)) {
            return false;
        }
        *value = rd16(&g_sector[off]);
        return true;
    }

    return false;
}

static bool fat_set_entry(uint32_t cluster, uint32_t value)
{
    uint32_t fat_offset;
    uint32_t sec;
    uint16_t off;
    uint8_t cache[SD_BLOCK_SIZE];
    uint32_t cached_lba = 0xFFFFFFFFUL;

    if (g_sd.fat_type == FAT32) {
        fat_offset = cluster * 4U;
        sec = g_sd.fat_start_lba + (fat_offset / SD_BLOCK_SIZE);
        off = (uint16_t)(fat_offset % SD_BLOCK_SIZE);
        if (!fat_read_sector_cached(sec, cache, &cached_lba)) {
            return false;
        }
        cache[off + 0U] = (uint8_t)(value & 0xFFU);
        cache[off + 1U] = (uint8_t)((value >> 8U) & 0xFFU);
        cache[off + 2U] = (uint8_t)((value >> 16U) & 0xFFU);
        cache[off + 3U] = (uint8_t)((cache[off + 3U] & 0xF0U) | ((value >> 24U) & 0x0FU));
        return fat_write_sector_all_fats(sec, g_sd.fats_count, cache);
    }

    if (g_sd.fat_type == FAT16) {
        fat_offset = cluster * 2U;
        sec = g_sd.fat_start_lba + (fat_offset / SD_BLOCK_SIZE);
        off = (uint16_t)(fat_offset % SD_BLOCK_SIZE);
        if (!fat_read_sector_cached(sec, cache, &cached_lba)) {
            return false;
        }
        cache[off + 0U] = (uint8_t)(value & 0xFFU);
        cache[off + 1U] = (uint8_t)((value >> 8U) & 0xFFU);
        return fat_write_sector_all_fats(sec, g_sd.fats_count, cache);
    }

    return false;
}

static bool fat_find_free_cluster(uint32_t *free_cluster)
{
    uint32_t max_cluster = ((g_sd.data_start_lba - g_sd.part_lba) / g_sd.sectors_per_cluster) + 1U;
    uint32_t c;
    uint32_t val;

    for (c = 2U; c <= max_cluster; c++) {
        if (!fat_get_entry(c, &val)) {
            return false;
        }
        if (val == 0U) {
            *free_cluster = c;
            return true;
        }
    }
    return false;
}

static bool name_to_83(const char *name, uint8_t out83[11])
{
    uint32_t i = 0U;
    uint32_t p = 0U;
    uint32_t ext_p = 8U;
    bool in_ext = false;
    char ch;

    for (i = 0U; i < 11U; i++) {
        out83[i] = ' ';
    }
    if (name == 0 || name[0] == '\0') {
        return false;
    }

    while ((ch = *name++) != '\0') {
        if (ch == '.') {
            if (in_ext) {
                return false;
            }
            in_ext = true;
            continue;
        }
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 'a' + 'A');
        }
        if (ch < 0x21 || ch > 0x7EU) {
            return false;
        }
        if (!in_ext) {
            if (p >= 8U) {
                return false;
            }
            out83[p++] = (uint8_t)ch;
        } else {
            if (ext_p >= 11U) {
                return false;
            }
            out83[ext_p++] = (uint8_t)ch;
        }
    }
    return p > 0U;
}

static bool root_find_free_dirent(uint32_t *entry_lba, uint16_t *entry_off)
{
    uint32_t sec;
    uint32_t i;
    uint32_t cluster;
    uint32_t next_cluster;

    if (g_sd.fat_type == FAT16) {
        for (sec = 0U; sec < g_sd.root_dir_sectors; sec++) {
            uint32_t lba = g_sd.root_dir_lba + sec;
            if (!sd_read_block(lba, g_sector)) {
                return false;
            }
            for (i = 0U; i < SD_BLOCK_SIZE; i += 32U) {
                if (g_sector[i] == 0x00U || g_sector[i] == 0xE5U) {
                    *entry_lba = lba;
                    *entry_off = (uint16_t)i;
                    return true;
                }
            }
        }
        return false;
    }

    if (g_sd.fat_type == FAT32) {
        cluster = g_sd.root_cluster;
        while (cluster >= 2U && !fat_is_eoc(cluster)) {
            uint32_t base = fat32_cluster_to_lba(cluster);
            for (sec = 0U; sec < g_sd.sectors_per_cluster; sec++) {
                uint32_t lba = base + sec;
                if (!sd_read_block(lba, g_sector)) {
                    return false;
                }
                for (i = 0U; i < SD_BLOCK_SIZE; i += 32U) {
                    if (g_sector[i] == 0x00U || g_sector[i] == 0xE5U) {
                        *entry_lba = lba;
                        *entry_off = (uint16_t)i;
                        return true;
                    }
                }
            }
            if (!fat_next_cluster(cluster, &next_cluster)) {
                return false;
            }
            cluster = next_cluster;
        }
    }

    return false;
}

bool sd_spi_root_file_exists_83(const char *name83)
{
    uint8_t needle[11];
    uint32_t sec;
    uint32_t i;
    uint32_t cluster;
    uint32_t next_cluster;
    bool same;
    uint8_t j;

    if (!g_sd.initialized) {
        return false;
    }
    if (!name_to_83(name83, needle)) {
        return false;
    }

    if (g_sd.fat_type == FAT16) {
        for (sec = 0U; sec < g_sd.root_dir_sectors; sec++) {
            if (!sd_read_block(g_sd.root_dir_lba + sec, g_sector)) {
                return false;
            }
            for (i = 0U; i < SD_BLOCK_SIZE; i += 32U) {
                if (g_sector[i] == 0x00U) {
                    return false;
                }
                if (g_sector[i] == 0xE5U || g_sector[i + 11U] == 0x0FU) {
                    continue;
                }
                same = true;
                for (j = 0U; j < 11U; j++) {
                    if (g_sector[i + j] != needle[j]) {
                        same = false;
                        break;
                    }
                }
                if (same) {
                    return true;
                }
            }
        }
        return false;
    }

    if (g_sd.fat_type == FAT32) {
        cluster = g_sd.root_cluster;
        while (cluster >= 2U && !fat_is_eoc(cluster)) {
            uint32_t base = fat32_cluster_to_lba(cluster);
            for (sec = 0U; sec < g_sd.sectors_per_cluster; sec++) {
                if (!sd_read_block(base + sec, g_sector)) {
                    return false;
                }
                for (i = 0U; i < SD_BLOCK_SIZE; i += 32U) {
                    if (g_sector[i] == 0x00U) {
                        return false;
                    }
                    if (g_sector[i] == 0xE5U || g_sector[i + 11U] == 0x0FU) {
                        continue;
                    }
                    same = true;
                    for (j = 0U; j < 11U; j++) {
                        if (g_sector[i + j] != needle[j]) {
                            same = false;
                            break;
                        }
                    }
                    if (same) {
                        return true;
                    }
                }
            }
            if (!fat_next_cluster(cluster, &next_cluster)) {
                return false;
            }
            cluster = next_cluster;
        }
    }

    return false;
}

bool sd_spi_write_file_root_83(const char *name83, const uint8_t *data, uint32_t size_bytes)
{
    uint8_t name_raw[11];
    uint32_t cluster_bytes;
    uint32_t need_clusters;
    uint32_t first_cluster = 0U;
    uint32_t prev_cluster = 0U;
    uint32_t cidx;
    uint32_t pos = 0U;
    uint32_t lba;
    uint32_t s;
    uint8_t sector_buf[SD_BLOCK_SIZE];
    uint32_t dir_lba;
    uint16_t dir_off;
    uint32_t cl;
    uint32_t eoc_value = (g_sd.fat_type == FAT32) ? 0x0FFFFFFFU : 0xFFFFU;

    if (!g_sd.initialized || data == 0 || size_bytes == 0U) {
        return false;
    }
    if (!name_to_83(name83, name_raw)) {
        return false;
    }

    cluster_bytes = (uint32_t)g_sd.sectors_per_cluster * SD_BLOCK_SIZE;
    need_clusters = (size_bytes + cluster_bytes - 1U) / cluster_bytes;
    if (need_clusters == 0U) {
        return false;
    }

    /* Шаг 1: резервируем цепочку свободных кластеров и сразу шьем ее в FAT. */
    for (cidx = 0U; cidx < need_clusters; cidx++) {
        if (!fat_find_free_cluster(&cl)) {
            return false;
        }
        if (first_cluster == 0U) {
            first_cluster = cl;
        }
        if (prev_cluster != 0U) {
            if (!fat_set_entry(prev_cluster, cl)) {
                return false;
            }
        }
        if (!fat_set_entry(cl, eoc_value)) {
            return false;
        }
        prev_cluster = cl;
    }

    /* Шаг 2: пишем payload по выделенной цепочке.
     *
     * Важно: признак конца цепочки хранится в FAT-значении "next cluster",
     * а не в текущем номере кластера. Поэтому сначала пишем данные текущего
     * кластера, затем читаем next из FAT и завершаем цикл на EOC.
     */
    cl = first_cluster;
    while (cl >= 2U && !fat_is_eoc(cl)) {
        uint32_t next_cluster = 0U;

        lba = fat32_cluster_to_lba(cl);
        for (s = 0U; s < g_sd.sectors_per_cluster; s++) {
            uint16_t bi;
            for (bi = 0U; bi < SD_BLOCK_SIZE; bi++) {
                if (pos < size_bytes) {
                    sector_buf[bi] = data[pos++];
                } else {
                    sector_buf[bi] = 0U;
                }
            }
            if (!sd_write_block(lba + s, sector_buf)) {
                return false;
            }
        }

        if (!fat_next_cluster(cl, &next_cluster)) {
            return false;
        }
        if (fat_is_eoc(next_cluster)) {
            break;
        }
        cl = next_cluster;
    }

    /* Шаг 3: создаем dirent в корневом каталоге. */
    if (!root_find_free_dirent(&dir_lba, &dir_off)) {
        return false;
    }
    if (!sd_read_block(dir_lba, g_sector)) {
        return false;
    }
    for (s = 0U; s < 11U; s++) {
        g_sector[dir_off + s] = name_raw[s];
    }
    g_sector[dir_off + 11U] = 0x20U;
    for (s = 12U; s < 32U; s++) {
        g_sector[dir_off + s] = 0U;
    }
    g_sector[dir_off + 26U] = (uint8_t)(first_cluster & 0xFFU);
    g_sector[dir_off + 27U] = (uint8_t)((first_cluster >> 8U) & 0xFFU);
    g_sector[dir_off + 20U] = (uint8_t)((first_cluster >> 16U) & 0xFFU);
    g_sector[dir_off + 21U] = (uint8_t)((first_cluster >> 24U) & 0xFFU);
    g_sector[dir_off + 28U] = (uint8_t)(size_bytes & 0xFFU);
    g_sector[dir_off + 29U] = (uint8_t)((size_bytes >> 8U) & 0xFFU);
    g_sector[dir_off + 30U] = (uint8_t)((size_bytes >> 16U) & 0xFFU);
    g_sector[dir_off + 31U] = (uint8_t)((size_bytes >> 24U) & 0xFFU);

    return sd_write_block(dir_lba, g_sector);
}

static bool tree_emit_line(char (*lines)[SD_SPI_TREE_LINE_LEN], uint32_t max_lines, uint32_t *line_count,
    uint8_t depth, const char *name, bool is_dir)
{
    uint32_t pos = 0U;
    uint32_t indent;
    char *dst;

    if (*line_count >= max_lines) {
        return false;
    }

    dst = lines[*line_count];
    for (indent = 0U; indent < (uint32_t)depth * 2U && (pos + 1U) < SD_SPI_TREE_LINE_LEN; indent++) {
        dst[pos++] = ' ';
    }

    while ((*name != '\0') && (pos + 2U) < SD_SPI_TREE_LINE_LEN) {
        dst[pos++] = *name++;
    }
    if (is_dir && (pos + 2U) < SD_SPI_TREE_LINE_LEN) {
        dst[pos++] = '/';
    }
    dst[pos] = '\0';
    (*line_count)++;
    return true;
}

static bool tree_walk_cluster_chain(uint32_t start_cluster, uint8_t depth, uint8_t max_depth,
    char (*lines)[SD_SPI_TREE_LINE_LEN], uint32_t max_lines, uint32_t *line_count)
{
    uint32_t cluster = start_cluster;
    uint32_t chain_loops = 0U;
    uint32_t sec;
    uint32_t i;

    while (cluster >= 2U && !fat_is_eoc(cluster) && chain_loops++ < 4096U) {
        uint32_t base = fat32_cluster_to_lba(cluster);
        for (sec = 0U; sec < g_sd.sectors_per_cluster; sec++) {
            if (!sd_read_block(base + sec, g_sector)) {
                return false;
            }
            for (i = 0U; i < SD_BLOCK_SIZE; i += 32U) {
                uint8_t *entry = &g_sector[i];
                uint8_t attr = entry[11];
                char name[20];
                bool is_dir;
                uint32_t child_cluster;

                if (entry[0] == 0x00U) {
                    return true;
                }
                if (entry[0] == 0xE5U || attr == 0x0FU || (attr & 0x08U) != 0U) {
                    continue;
                }

                name83_to_cstr(entry, name, sizeof(name));
                is_dir = ((attr & 0x10U) != 0U);
                if (!tree_emit_line(lines, max_lines, line_count, depth, name, is_dir)) {
                    return true;
                }

                if (is_dir && depth < max_depth && !entry_is_dot_dir(name)) {
                    child_cluster = entry_first_cluster(entry);
                    if (child_cluster >= 2U) {
                        if (!tree_walk_cluster_chain(child_cluster, (uint8_t)(depth + 1U), max_depth, lines, max_lines,
                                line_count)) {
                            return false;
                        }
                        if (*line_count >= max_lines) {
                            return true;
                        }
                    }
                }
            }
        }
        if (!fat_next_cluster(cluster, &cluster)) {
            return false;
        }
    }
    return true;
}

static bool tree_walk_root_fat16(char (*lines)[SD_SPI_TREE_LINE_LEN], uint32_t max_lines, uint32_t *line_count,
    uint8_t max_depth)
{
    uint32_t sec;
    uint32_t i;

    for (sec = 0U; sec < g_sd.root_dir_sectors; sec++) {
        if (!sd_read_block(g_sd.root_dir_lba + sec, g_sector)) {
            return false;
        }
        for (i = 0U; i < SD_BLOCK_SIZE; i += 32U) {
            uint8_t *entry = &g_sector[i];
            uint8_t attr = entry[11];
            char name[20];
            bool is_dir;
            uint32_t child_cluster;

            if (entry[0] == 0x00U) {
                return true;
            }
            if (entry[0] == 0xE5U || attr == 0x0FU || (attr & 0x08U) != 0U) {
                continue;
            }

            name83_to_cstr(entry, name, sizeof(name));
            is_dir = ((attr & 0x10U) != 0U);
            if (!tree_emit_line(lines, max_lines, line_count, 0U, name, is_dir)) {
                return true;
            }

            if (is_dir && max_depth > 0U && !entry_is_dot_dir(name)) {
                child_cluster = entry_first_cluster(entry);
                if (child_cluster >= 2U) {
                    if (!tree_walk_cluster_chain(child_cluster, 1U, max_depth, lines, max_lines, line_count)) {
                        return false;
                    }
                    if (*line_count >= max_lines) {
                        return true;
                    }
                }
            }
        }
    }
    return true;
}

bool sd_spi_init(void)
{
    uint32_t i;
    uint8_t r1;
    uint8_t r7_2;
    uint8_t r7_3;
    uint8_t ocr0;

    g_sd.initialized = false;
    g_sd.fat_type = FAT_NONE;

    spi1_ensure_master_mode0();
    sd_cs_set(true);
    tft_cs_set(true);

    for (i = 0U; i < 12U; i++) {
        (void)spi1_xfer_u8(0xFFU);
    }

    r1 = sd_send_cmd(SD_CMD0, 0U, 0x95U);
    sd_end_cmd();
    if (r1 != 0x01U) {
        itm_trace_puts("sd: CMD0 failed\r\n");
        return false;
    }

    r1 = sd_send_cmd(SD_CMD8, 0x000001AAUL, 0x87U);
    if (r1 == 0x01U) {
        (void)spi1_xfer_u8(0xFFU);
        (void)spi1_xfer_u8(0xFFU);
        r7_2 = spi1_xfer_u8(0xFFU);
        r7_3 = spi1_xfer_u8(0xFFU);
        g_sd.high_capacity = true;
        if ((r7_2 != 0x01U) || (r7_3 != 0xAAU)) {
            sd_end_cmd();
            itm_trace_puts("sd: CMD8 echo mismatch\r\n");
            return false;
        }
    } else {
        g_sd.high_capacity = false;
    }
    sd_end_cmd();

    for (i = 0U; i < 5000U; i++) {
        r1 = sd_send_cmd(SD_CMD55, 0U, 0x01U);
        sd_end_cmd();
        if (r1 > 0x01U) {
            continue;
        }

        r1 = sd_send_cmd(SD_ACMD41, g_sd.high_capacity ? 0x40000000UL : 0U, 0x01U);
        sd_end_cmd();
        if (r1 == 0x00U) {
            break;
        }
        timebase_delay_ms(1U);
    }

    if (r1 != 0x00U) {
        itm_trace_puts("sd: ACMD41 timeout\r\n");
        return false;
    }

    r1 = sd_send_cmd(SD_CMD58, 0U, 0x01U);
    if (r1 != 0x00U) {
        sd_end_cmd();
        itm_trace_puts("sd: CMD58 failed\r\n");
        return false;
    }
    ocr0 = spi1_xfer_u8(0xFFU);
    (void)spi1_xfer_u8(0xFFU);
    (void)spi1_xfer_u8(0xFFU);
    (void)spi1_xfer_u8(0xFFU);
    sd_end_cmd();
    g_sd.high_capacity = ((ocr0 & 0x40U) != 0U);

    if (!g_sd.high_capacity) {
        r1 = sd_send_cmd(SD_CMD16, SD_BLOCK_SIZE, 0x01U);
        sd_end_cmd();
        if (r1 != 0x00U) {
            itm_trace_puts("sd: CMD16 failed\r\n");
            return false;
        }
    }

    spi1_set_baud_bits(0x1U); /* div4 */

    if (!fat_mount()) {
        itm_trace_puts("sd: FAT mount failed\r\n");
        return false;
    }

    g_sd.initialized = true;
    return true;
}

bool sd_spi_is_high_capacity(void)
{
    return g_sd.high_capacity;
}

uint32_t sd_spi_list_tree(char (*lines)[SD_SPI_TREE_LINE_LEN], uint32_t max_lines, uint8_t max_depth)
{
    uint32_t count = 0U;

    if (!g_sd.initialized || lines == 0 || max_lines == 0U) {
        return 0U;
    }

    if (g_sd.fat_type == FAT16) {
        if (!tree_walk_root_fat16(lines, max_lines, &count, max_depth)) {
            return 0U;
        }
        return count;
    }

    if (g_sd.fat_type == FAT32) {
        if (!tree_walk_cluster_chain(g_sd.root_cluster, 0U, max_depth, lines, max_lines, &count)) {
            return 0U;
        }
        return count;
    }

    return 0U;
}

static void print_entry(const char *line)
{
    itm_trace_puts("  ");
    itm_trace_puts(line);
    itm_trace_puts("\r\n");
}

void sd_spi_print_root_dir_itm(void)
{
    char lines[64][SD_SPI_TREE_LINE_LEN];
    uint32_t i;
    uint32_t n;

    if (!g_sd.initialized) {
        itm_trace_puts("sd: not initialized\r\n");
        return;
    }

    itm_trace_puts("sd: root directory\r\n");
    n = sd_spi_list_tree(lines, 64U, 1U);
    if (n == 0U) {
        itm_trace_puts("sd: no entries or read error\r\n");
        return;
    }
    for (i = 0U; i < n; i++) {
        print_entry(lines[i]);
    }
}
