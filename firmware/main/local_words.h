#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
enum { LUME_WORD_COUNT=16, LUME_WORD_SAMPLES=2 };
const char *lume_word_label(int index);
char lume_word_key(int index);
// Retorna -1 quando a amostra não é utilizável.
int lume_words_feature(const uint8_t *wav,size_t length,uint8_t *feature);
void lume_words_init(void);
bool lume_words_ready(void);
void lume_words_train_begin(void);
bool lume_words_train_add(int token,int sample,const uint8_t *feature);
esp_err_t lume_words_train_save(void);
int lume_words_match(const uint8_t *feature,int *score,int *runner_up);
enum { LUME_WORD_FEATURE_BYTES=24*8 };
