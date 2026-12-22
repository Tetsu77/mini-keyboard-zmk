/*
 * 开机时读取按键状态，选择对应的蓝牙 profile。
 *
 * 按住按键 1 开机 -> profile 0（手机）
 * 按住按键 2 开机 -> profile 1（电脑）
 * 按住按键 3 开机 -> profile 2（阅读器）
 *
 * 只在启动后读取一次，不影响平时的长按行为。
 */

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zmk/ble.h>

LOG_MODULE_REGISTER(boot_profile, CONFIG_ZMK_LOG_LEVEL);

/* 与 mini_keyboard.overlay 的 kscan 顺序对应：
 * 按键1 = P0.29，按键2 = P0.02，按键3 = P0.20（已按实际焊接对调）
 */
#define BOOT_KEY1_PIN 29
#define BOOT_KEY2_PIN 2
#define BOOT_KEY3_PIN 20

static const struct device *gpio0;

static void boot_profile_work(struct k_work *work);

static K_WORK_DELAYABLE_DEFINE(boot_profile_work_item, boot_profile_work);

static int boot_profile_select(void) {
    if (gpio0 == NULL || !device_is_ready(gpio0)) {
        return -ENODEV;
    }

    /* 不重新 configure：这些脚已由 kscan 配成输入上拉，
     * 这里只读原始电平，避免改掉 kscan 的 active-low 配置。
     * 按下 = 低电平 = 0。 */
    bool k1 = (gpio_pin_get_raw(gpio0, BOOT_KEY1_PIN) == 0);
    bool k2 = (gpio_pin_get_raw(gpio0, BOOT_KEY2_PIN) == 0);
    bool k3 = (gpio_pin_get_raw(gpio0, BOOT_KEY3_PIN) == 0);

    int count = (int)k1 + (int)k2 + (int)k3;

    /* 三个键同时按住时交给组合键处理（忘记所有蓝牙设备），这里不切换。 */
    if (count != 1) {
        return 0;
    }

    if (k1) {
        LOG_INF("boot: select BLE profile 0 (phone)");
        return zmk_ble_prof_select(0);
    } else if (k2) {
        LOG_INF("boot: select BLE profile 1 (computer)");
        return zmk_ble_prof_select(1);
    } else if (k3) {
        LOG_INF("boot: select BLE profile 2 (reader)");
        return zmk_ble_prof_select(2);
    }

    return 0;
}

static void boot_profile_work(struct k_work *work) {
    (void)work;
    boot_profile_select();
}

static int boot_profile_init(void) {
    gpio0 = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (gpio0 == NULL || !device_is_ready(gpio0)) {
        return -ENODEV;
    }

    /* 等 ZMK / 设置加载完成后再读一次按键状态。 */
    k_work_schedule(&boot_profile_work_item, K_MSEC(400));
    return 0;
}

SYS_INIT(boot_profile_init, APPLICATION, 95);
