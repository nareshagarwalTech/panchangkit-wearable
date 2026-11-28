# ble-spec

Everything an RTOS watch vendor needs to show a Panchang without running an ephemeris.

| File | What it is |
| :--- | :--- |
| [`../docs/OEM_BLE_SPEC.md`](../docs/OEM_BLE_SPEC.md) | Byte-level format, the "what is it now" algorithm, GATT transport, worked example |
| [`panchang_ble_decoder.h`](panchang_ble_decoder.h) | Single-header firmware decoder. Integer-only, no libm, no heap, MIT |
| [`sample/new_delhi_2025-06-01_30d.bin`](sample/new_delhi_2025-06-01_30d.bin) | 498-byte reference payload (30 days) |
| [`sample/new_delhi_2025-06-01_30d.json`](sample/new_delhi_2025-06-01_30d.json) | The same table as JSON |

Minimal firmware use:

```c
#define PKBLE_IMPLEMENTATION
#include "panchang_ble_decoder.h"

/* after the BLE transfer completes */
if (pkble_validate(payload, payload_len) != PKBLE_OK) { keep_previous_table(); return; }

/* on every display refresh */
pkble_now_t now;
if (pkble_now(payload, rtc_days_since_1970_local(), rtc_minute_of_day(), &now) == PKBLE_OK) {
    draw_tithi(now.paksha, now.tithi_in_paksha);   /* e.g. "Shukla 11" */
    draw_masa(now.masa, now.flags & PKBLE_FLAG_ADHIKA);
    draw_moon(now.moon_phase, now.moon_illum_pct); /* 0 = new .. 4 = full .. 7 = waning crescent */
    if (now.in_rahu_kalam) draw_rahu_badge();
} else {
    draw_sync_needed();
}
```

Generate your own payloads from the repository root:

```bash
make cli
```

```bash
./build/panchang-cli ble 19.0760 72.8777 330 2025-07-01 30 mumbai.bin amanta
```

The decoder is exercised by `make test` (section 7): it must agree with the full engine at
every sampled minute of two 30-day payloads.
