#!/bin/sh
# ST'nin STM32G4 kütüphanelerini sabit sürümleriyle indirir. Sürüm değiştirirsen kartta baştan dene.
set -e
K="${1:-kutuphane}"
al() { # klasör adres commit
    [ -d "$K/$1/.git" ] || git init -q "$K/$1"
    git -C "$K/$1" fetch -q --depth 1 "https://github.com/STMicroelectronics/$2" "$3"
    git -C "$K/$1" checkout -q FETCH_HEAD
    echo "$1: $3"
}
al hal      stm32g4xx_hal_driver a6001282dfacfff57e9710250f15e4333b578865
al cmsis-g4 cmsis_device_g4      025330caaa70b6c92d62e8a1dc4a83942441abb4
al cmsis    cmsis_core           1f0cb46299afcb71934d25ce1763915d407c2a5b
touch "$K/tamam"
