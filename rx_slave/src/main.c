#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/sys/iterable_sections.h>

#define SAMPLE_NO 64
#define NUM_BLOCKS 25
#define BLOCK_SIZE (SAMPLE_NO * 2 * sizeof(int16_t))

#ifdef CONFIG_NOCACHE_MEMORY
    #define MEM_SLAB_CACHE_ATTR __nocache
#else
    #define MEM_SLAB_CACHE_ATTR
#endif

static char MEM_SLAB_CACHE_ATTR __aligned(WB_UP(32))
    _k_mem_slab_buf_rx[(NUM_BLOCKS) * WB_UP(BLOCK_SIZE)];

static STRUCT_SECTION_ITERABLE(k_mem_slab, rx_mem_slab) =
    Z_MEM_SLAB_INITIALIZER(rx_mem_slab, _k_mem_slab_buf_rx,
                            WB_UP(BLOCK_SIZE), NUM_BLOCKS);

int main(void)
{
    void *rx_block;
    struct i2s_config i2s_cfg;
    int ret;
    size_t rx_size;
    uint32_t rx_count = 0;
    const struct device *dev_i2s = DEVICE_DT_GET(DT_ALIAS(i2s_rx));

    printf("\n");
    printf("================================================\n");
    printf("         I2S RX SLAVE - Board 2\n");
    printf("================================================\n");
    printf("Connections:\n");
    printf("  P0.02 (D6) <- Board1 P0.04 (Data)\n");
    printf("  P0.06 (D1) <- Board1 P0.06 (Clock)\n");
    printf("  P0.05 (D2) <- Board1 P0.05 (WS)\n");
    printf("  GND        <- Board1 GND\n");
    printf("================================================\n\n");

    if (!device_is_ready(dev_i2s)) {
        printf("ERROR: I2S device not ready\n");
        return -ENODEV;
    }
    printf("✓ I2S device ready\n");

    /* RX Slave Configuration */
    i2s_cfg.word_size = 16U;
    i2s_cfg.channels = 2U;
    i2s_cfg.format = I2S_FMT_DATA_FORMAT_I2S;
    i2s_cfg.frame_clk_freq = 44100;
    i2s_cfg.block_size = BLOCK_SIZE;
    i2s_cfg.timeout = 5000;
    i2s_cfg.options = I2S_OPT_FRAME_CLK_SLAVE | I2S_OPT_BIT_CLK_SLAVE;
    i2s_cfg.mem_slab = &rx_mem_slab;

    ret = i2s_configure(dev_i2s, I2S_DIR_RX, &i2s_cfg);
    if (ret < 0) {
        printf("ERROR: RX configure failed: %d\n", ret);
        return ret;
    }
    printf("✓ RX configured (Slave mode)\n");

    printf("\nStarting RX... Waiting for TX transmission\n");

    ret = i2s_trigger(dev_i2s, I2S_DIR_RX, I2S_TRIGGER_START);
    if (ret < 0) {
        printf("ERROR: RX start failed: %d\n", ret);
        return ret;
    }
    printf("✓ RX started - Listening...\n\n");

    printf("START\n");  /* Python capture marker */

    /* Receive loop */
    while (rx_count < 20) {  /* Receive 20 blocks */
        ret = i2s_read(dev_i2s, &rx_block, &rx_size);
        
        if (ret == 0) {
            int16_t *samples = (int16_t *)rx_block;
            int num_samples = rx_size / sizeof(int16_t);

            /* Print samples for Python capture */
            for (int i = 0; i < num_samples; i++) {
                printf("%d\n", samples[i]);
                
                /* Throttle output */
                if ((i & 0x0F) == 0x0F) {
                    k_msleep(1);
                }
            }

            rx_count++;
            printf("# RX Block %d complete (%d bytes)\n", rx_count, rx_size);

            /* Free buffer */
            k_mem_slab_free(&rx_mem_slab, &rx_block);

        } else if (ret == -EAGAIN) {
            /* No data yet */
            k_msleep(10);
        } else {
            printf("ERROR: RX read failed: %d\n", ret);
            break;
        }
    }

    printf("END\n");  /* Python capture marker */

    /* Stop RX */
    ret = i2s_trigger(dev_i2s, I2S_DIR_RX, I2S_TRIGGER_STOP);

    printf("\n================================================\n");
    printf("RX Complete! Received %d blocks\n", rx_count);
    printf("================================================\n");

    return 0;
}

