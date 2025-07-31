#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"

#include "esp_aec.h"

#include "SDCard.h"
#include "audio.h"

// 禁用结构体内存对齐（确保字段紧密排列，避免编译器填充）
#pragma pack(push, 1)

typedef struct
{
    // --- RIFF块 ---
    uint8_t riff_id[4];     // 固定为"RIFF" (大端存储: 'R','I','F','F')
    uint32_t riff_size;     // 文件总大小减8字节（从下一个字段开始计算）
    uint8_t wave_format[4]; // 固定为"WAVE" ('W','A','V','E')

    // --- fmt子块 ---
    uint8_t fmt_id[4];        // 固定为"fmt " ('f','m','t',' ')
    uint32_t fmt_size;        // fmt子块大小（通常为16字节）
    uint16_t audio_format;    // 音频格式（1=PCM线性量化）
    uint16_t num_channels;    // 声道数（1=单声道，2=双声道）
    uint32_t sample_rate;     // 采样率（Hz，如44100）
    uint32_t byte_rate;       // 每秒字节数 = sample_rate * num_channels * bits_per_sample / 8
    uint16_t block_align;     // 每个样本的字节对齐数 = num_channels * bits_per_sample / 8
    uint16_t bits_per_sample; // 每个采样的位数（如16bit）

    // --- data子块 ---
    uint8_t data_id[4]; // 固定为"data" ('d','a','t','a')
    uint32_t data_size; // 音频数据总字节数
} WAVHeader;

// 恢复默认内存对齐
#pragma pack(pop)

uint8_t wav_head[sizeof(WAVHeader)];
int16_t wav_data[1024];
size_t size;

void save_wav(char *path, int ms)
{
    FILE *fp = fopen(path, "w");
    if (fp == NULL)
    {
        printf("open file failed\n");
        return;
    }
    WAVHeader head = {
        .riff_id = {'R', 'I', 'F', 'F'},
        .riff_size = 16 * ms * 2 * 2 + sizeof(WAVHeader) - 8,
        .wave_format = {'W', 'A', 'V', 'E'},
        .fmt_id = {'f', 'm', 't', ' '},
        .fmt_size = 16,
        .audio_format = 1,
        .num_channels = 2,
        .sample_rate = 16000,
        .byte_rate = 16000 * 2 * 2,
        .block_align = 4,
        .bits_per_sample = 16,
        .data_id = {'d', 'a', 't', 'a'},
        .data_size = 16 * ms * 2 * 2,
    };
    fwrite(&head, sizeof(WAVHeader), 1, fp);
    for (int i = 0; i < ms; i++)
    {
        int16_t data[16 * 4];
        int16_t indata[16 * 2];
        bsp_get_feed_data(true, data, sizeof(data));
        for (int j = 0; j < 16; j++)
        {
            indata[j * 2] = data[j * 4 + 1];
            indata[j * 2 + 1] = data[j * 4 + 3];
        }
        fwrite(indata, sizeof(int16_t) * 16 * 2, 1, fp);
    }
    fclose(fp);
}

// 保存音频文件，使用AEC回声消除
void save_wav2(char *path, int ms)
{
    FILE *fp = fopen(path, "w");
    if (fp == NULL)
    {
        printf("open file failed\n");
        return;
    }
    WAVHeader head = {
        .riff_id = {'R', 'I', 'F', 'F'},
        .riff_size = 16 * ms * 2 * 2 + sizeof(WAVHeader) - 8,
        .wave_format = {'W', 'A', 'V', 'E'},
        .fmt_id = {'f', 'm', 't', ' '},
        .fmt_size = 16,
        .audio_format = 1,
        .num_channels = 2,
        .sample_rate = 16000,
        .byte_rate = 16000 * 2 * 2,
        .block_align = 4,
        .bits_per_sample = 16,
        .data_id = {'d', 'a', 't', 'a'},
        .data_size = 16 * ms * 2 * 2,
    };
    fwrite(&head, sizeof(WAVHeader), 1, fp);

    aec_handle_t *aec_handle = aec_create(AEC_SAMPLE_RATE, 4, 2, AEC_MODE_SR_LOW_COST);
    if (aec_handle == NULL)
    {
        printf("AEC实例创建失败\n");
        return;
    }
    int frame_size = aec_get_chunksize(aec_handle);
    if (frame_size <= 0)
    {
        printf("获取帧大小失败\n");
        aec_destroy(aec_handle);
        return;
    }
    printf("帧大小: %d\n", frame_size);

    for (int i = 0; i < 16 * ms / frame_size; i++)
    {
        int16_t data[frame_size * 4];
        int16_t mic_data[frame_size * 2];
        int16_t ref_data[frame_size];
        bsp_get_feed_data(true, data, sizeof(data));
        for (int j = 0; j < frame_size; j++)
        {
            mic_data[j] = data[j * 4 + 1];
            mic_data[j + frame_size] = data[j * 4 + 3];
            ref_data[j] = data[j * 4 + 0];
        }
        int16_t out_data[frame_size * 2], write_data[frame_size * 2];
        aec_process(aec_handle, mic_data, ref_data, out_data);
        for (int j = 0; j < frame_size; j++)
        {
            write_data[j * 2] = out_data[j];
            write_data[j * 2 + 1] = out_data[j + frame_size];
        }
        fwrite(write_data, sizeof(int16_t) * frame_size * 2, 1, fp);
    }

    fclose(fp);
    aec_destroy(aec_handle);
}

void task(void *pvParameters)
{
    save_wav2("/sdcard/output3.wav", 30000);
    printf("ok\n");
    while (1)
    {
        vTaskDelay(100);
    }
}

void app_main(void)
{
    SDCard_Init();
    bsp_codec_init();

    FILE *fp = fopen("/sdcard/max/wav/output2.wav", "r");
    fread(wav_head, sizeof(WAVHeader), 1, fp);
    printf("channels: %d, rate: %ld, data_size: %ld\n", ((WAVHeader *)wav_head)->num_channels, ((WAVHeader *)wav_head)->sample_rate, ((WAVHeader *)wav_head)->riff_size + 8 - sizeof(WAVHeader));
    bsp_codec_mute_set(false);
    bsp_codec_volume_set(70, NULL);
    xTaskCreate(task, "task", 1024 * 16, NULL, 5, NULL);
    for (int i = 0; i < (((WAVHeader *)wav_head)->riff_size + 8 - sizeof(WAVHeader)) / 2 / 1024; i++)
    {
        fread(wav_data, sizeof(int16_t) * 1024, 1, fp);
        bsp_i2s_write(wav_data, 1024 * 2, &size, 1000);
        // bsp_i2s_write(wav_data, 1024 * 2, &size, 1000);
    }
    fread(wav_data, sizeof(int16_t) * (((WAVHeader *)wav_head)->riff_size + 8 - sizeof(WAVHeader)) / 2 % 1024, 1, fp);
    bsp_i2s_write(wav_data, (((WAVHeader *)wav_head)->riff_size + 8 - sizeof(WAVHeader)) / 2 % 1024 * 2, &size, 1000);

    fclose(fp);
}