# PanchangKit OEM BLE payload specification

**Format version 1** · payload type `PK` · status: stable

This document is for firmware engineers adding a Hindu Panchang display to an RTOS smartwatch
that cannot run an ephemeris. The phone computes a table of up to 60 days with the C99 engine
and sends it over BLE; the watch stores the bytes and answers "what is the tithi right now?"
with integer comparisons only.

| | |
| :--- | :--- |
| Payload for 30 days | **498 bytes** (16 header + 30 × 16 + 2 CRC) |
| JSON equivalent, 30 days | about 1.1 KB |
| Watch-side RAM | payload (498 B, may live in flash) + about 40 B of stack while decoding |
| Watch-side code | `ble-spec/panchang_ble_decoder.h`, about 1 KB of text (x86-64, `-Os`; not yet measured on Cortex-M) |
| Watch-side requirements | RTC with local date and time. No float, no libm, no heap |
| Generator | `panchang_pack_ble_binary()` in `core-c`, or `panchang-cli ble …` |

The 4 KB RAM budget in the project brief is met with a wide margin: even a firmware that copies
the whole payload into RAM and decodes one day uses about 540 bytes.

## 1. Byte order and conventions

- All multi-byte integers are **little-endian**.
- "Minutes" always means minutes after **local midnight of that record's civil date**. A value
  of 1440 or more means the event falls on the following date (`1503` = 01:03 next day).
- Times are rounded to the nearest minute.
- A record describes the **panchang day**, which runs from that date's sunrise to the next
  sunrise. The tithi and nakshatra stored are the ones prevailing at sunrise.

## 2. Layout

```
offset 0                16               16 + 16·N        16 + 16·N + 2
       ┌────────────────┬────────────────┬─────┬──────────┬──────────┐
       │ header (16)    │ record 0 (16)  │ ... │ record N-1│ CRC (2) │
       └────────────────┴────────────────┴─────┴──────────┴──────────┘
```

### 2.1 Header (16 bytes)

| Offset | Size | Type | Field | Notes |
| ---: | ---: | :--- | :--- | :--- |
| 0 | 1 | u8 | `magic0` | `0x50` (`'P'`) |
| 1 | 1 | u8 | `magic1` | `0x4B` (`'K'`) |
| 2 | 1 | u8 | `version` | `1` |
| 3 | 1 | u8 | `day_count` | N, 1…60 |
| 4 | 4 | u32 | `start_day` | Days since 1970-01-01 of record 0's local civil date |
| 8 | 2 | i16 | `utc_offset_min` | Civil UTC offset the table was computed for |
| 10 | 2 | i16 | `latitude_cdeg` | Degrees × 100, north positive |
| 12 | 2 | i16 | `longitude_cdeg` | Degrees × 100, east positive |
| 14 | 1 | u8 | `options` | bit 0: month naming, 0 = Amanta, 1 = Purnimanta. Bits 1–7 reserved, zero |
| 15 | 1 | u8 | `record_size` | `16` in version 1 |

**Use `record_size` as the stride** between records rather than a hard-coded 16. A later minor
revision may append fields to each record; a version-1 decoder that honours the stride keeps
working and simply ignores the extra bytes.

### 2.2 Day record (16 bytes)

| Offset | Size | Type | Field | Notes |
| ---: | ---: | :--- | :--- | :--- |
| 0 | 1 | u8 | `tithi_weekday` | bits 0–4: tithi − 1 (0…29). bits 5–7: weekday, 0 = Sunday |
| 1 | 1 | u8 | `nakshatra` | bits 0–4: nakshatra − 1 (0…26). bits 5–7 reserved |
| 2 | 1 | u8 | `masa` | bits 0–3: 0 = Chaitra … 11 = Phalguna, already in the header's naming mode. bits 4–7 reserved |
| 3 | 1 | u8 | `flags` | See 2.3 |
| 4 | 2 | u16 | `sunrise_min` | |
| 6 | 2 | u16 | `sunset_min` | |
| 8 | 2 | u16 | `tithi_end_min` | End of the sunrise tithi. Always later than `sunrise_min` |
| 10 | 2 | u16 | `tithi2_end_min` | End of the *following* tithi if that also happens before the next sunrise (kshaya tithi); otherwise `0` |
| 12 | 2 | u16 | `nakshatra_end_min` | End of the sunrise nakshatra |
| 14 | 2 | u16 | `nakshatra2_end_min` | End of the following nakshatra if before the next sunrise; otherwise `0` |

Tithi numbering: 1…15 are Shukla Paksha (15 = Purnima), 16…30 are Krishna Paksha
(30 = Amavasya). Day within the fortnight = `tithi > 15 ? tithi − 15 : tithi`.

### 2.3 Flags

| Bit | Mask | Name | Set when |
| ---: | :--- | :--- | :--- |
| 0 | `0x01` | `EKADASHI` | Tithi 11 or 26 prevails at sunrise (or is the kshaya tithi of this day) |
| 1 | `0x02` | `PRADOSH` | Tithi 13 or 28 prevails at sunset |
| 2 | `0x04` | `SANKASHTI` | Tithi 19 prevails at moonrise |
| 3 | `0x08` | `PURNIMA` | Tithi 15 at sunrise (or kshaya) |
| 4 | `0x10` | `AMAVASYA` | Tithi 30 at sunrise (or kshaya) |
| 5 | `0x20` | `KSHAYA` | `tithi2_end_min` is non-zero |
| 6 | `0x40` | `VRIDDHI` | The sunrise tithi also prevails at the previous or the next sunrise |
| 7 | `0x80` | `ADHIKA` | The lunar month is an intercalary (leap) month |

### 2.4 Trailer

`CRC-16/CCITT-FALSE` over every preceding byte: polynomial `0x1021`, initial value `0xFFFF`,
no reflection, no final XOR. Check value for the ASCII string `123456789` is `0x29B1`.

## 3. Resolving "now" on the watch

Inputs: the RTC's local civil date as days since 1970-01-01 (`local_day`) and the local time
as minutes after midnight (`minute`).

```
idx = local_day − start_day                 # must satisfy 0 ≤ idx < day_count
rel = minute
if minute < record[idx].sunrise_min:        # before today's sunrise the previous
    if idx == 0: return OUT_OF_RANGE        # panchang day is still in force
    idx −= 1
    rel += 1440
d = record[idx]

steps = 0
if rel ≥ d.tithi_end_min:
    steps = 1
    if d.tithi2_end_min ≠ 0 and rel ≥ d.tithi2_end_min:
        steps = 2
tithi_now = ((d.tithi − 1 + steps) mod 30) + 1

# nakshatra: identical, with nakshatra_end_min / nakshatra2_end_min and mod 27
# masa, flags, weekday: take them from d (they belong to the panchang day)
```

Two endings is the maximum: a tithi lasts 19–27 hours and a nakshatra 20–28 hours, so a third
ending cannot fit between consecutive sunrises.

**Moon phase** needs no stored field either. A tithi is 12° of Moon–Sun elongation, so the
middle of tithi `t` sits at `(t − 0.5) × 12°`:

```
phase = ((2·tithi_now − 1) × 12 + 45) / 90  mod 8        # integer division
        # 0 new, 1 waxing crescent, 2 first quarter, 3 waxing gibbous,
        # 4 full, 5 waning gibbous, 6 last quarter, 7 waning crescent

lit%  = LIT[tithi_now ≤ 15 ? tithi_now − 1 : 30 − tithi_now]
LIT   = {0, 2, 7, 13, 21, 30, 40, 50, 60, 70, 79, 87, 93, 98, 100}
```

That gives tithis 14–17 as full, 29, 30, 1 and 2 as new, and both Ashtamis as the quarters. The
percentage is the mid-tithi value; against the engine's exact illumination it was never more
than 6 points off in the test sweep.

**Vikram and Shaka Samvat years** also need no stored field. Take the Gregorian year `Y` and
month `M` of the panchang day and its Amanta month `a` (0 = Chaitra):

```
a      = masa                                   # Amanta table
a      = (masa + 11) mod 12                     # Purnimanta table, tithi > 15, ADHIKA flag clear
begun  = M ≥ 5  or  (M ≥ 3 and a ≤ 5)           # has this year's Chaitra Shukla 1 passed?
shaka  = Y − (begun ? 78 : 79)
vikram = shaka + 135                            # Chaitradi (North India)
vikram_kartikadi = shaka + (a ≥ 7 ? 135 : 134)  # Gujarat: new year the day after Diwali
```

This works because Chaitra Shukla 1 always falls between mid-March and mid-April.

**Gregorian date and year** come from the watch's own RTC. To cross-check, `start_day + idx`
is the record's date as days since 1970-01-01.

**Rahu Kalam** needs no stored field. Split the daytime into eight equal parts and take the
part given by the weekday (`d.weekday`, 0 = Sunday): `{7, 1, 6, 4, 5, 3, 2}` (0-based).

```
span  = d.sunset_min − d.sunrise_min
start = d.sunrise_min + span × seg[weekday] / 8
end   = d.sunrise_min + span × (seg[weekday] + 1) / 8
```

**Valid window.** From sunrise of record 0 until midnight at the end of the last record's
date. Outside it the watch must not guess: show a "sync needed" state. A host that wants the
watch to be correct from the moment of transfer should start the table at *yesterday's* date,
so that the hours before today's sunrise are covered.

`ble-spec/panchang_ble_decoder.h` implements all of the above in one header
(`pkble_validate`, `pkble_day`, `pkble_now`). The test suite walks two 30-day payloads in
7-minute steps and checks that this decoder names the same tithi, nakshatra, moon phase and era years as
the full ephemeris engine at each of 12,237 instants.

## 4. Worked example

`ble-spec/sample/new_delhi_2025-06-01_30d.bin`: New Delhi, 30 days from 2025-06-01,
Purnimanta. Regenerate it with `make samples`.

Header:

```
50 4b 01 1e 10 4f 00 00 4a 01 2d 0b 29 1e 01 10
│  │  │  │  └─────────┘ └───┘ └───┘ └───┘ │  └ record_size = 16
│  │  │  │   start_day   +330  28.61 77.21└ options: Purnimanta
│  │  │  └ day_count = 30
│  │  └ version 1          start_day 0x00004f10 = 20240 = 2025-06-01
└──┴ "PK"
```

Record 0 (Sunday 2025-06-01):

```
05 08 02 00 44 01 83 04 b0 04 00 00 11 05 00 00
│  │  │  │  └───┘ └───┘ └───┘ └───┘ └───┘ └───┘
│  │  │  │  324   1155  1200  0     1297  0
│  │  │  │  05:24 19:15 20:00 none  21:37 none
│  │  │  └ flags: none
│  │  └ masa 2 = Jyeshtha
│  └ nakshatra 8 + 1 = 9, Ashlesha
└ 0x05: weekday 0 (Sunday), tithi 5 + 1 = 6, Shukla Shashthi
```

Record 20 (Saturday 2025-06-21), a kshaya day:

```
d8 00 03 21 44 01 8a 04 b7 01 ac 06 a6 04 00 00
```

`0xd8` = weekday 6, tithi 24 + 1 = 25 (Krishna Dashami). Flags `0x21` = `KSHAYA | EKADASHI`.
`tithi_end_min` = 439 (07:19), `tithi2_end_min` = 1708 (04:28 the next morning). So Dashami
ends at 07:19, Ekadashi runs from 07:19 to 04:28 and never sees a sunrise, and Dwadashi is
already running at the next sunrise. A watch at 12:00 that day computes `steps = 1` and shows
tithi 26, Krishna Ekadashi.

Trailer: `29 a0` → CRC `0xa029`.

## 5. JSON form

`panchang_generate_schedule_json()` emits the same table for hosts or watches that prefer text:

```json
{"v":1,"lat":28.6139,"lon":77.2090,"tz":19800,"trad":1,"start":"2025-06-01",
 "cols":"t,n,m,sr,ss,te,te2,ne,ne2,f",
 "days":[[6,9,2,324,1155,1200,0,1297,0,0],[7,10,2,323,1155,1236,0,1376,0,0], …]}
```

Columns map one-to-one onto the binary record: tithi (1…30), nakshatra (1…27), masa, sunrise,
sunset, tithi end, second tithi end, nakshatra end, second nakshatra end, flags. `tz` is in
seconds, `trad` is 0 for Amanta and 1 for Purnimanta. Weekday is not included because it follows
from `start`.

## 6. Suggested GATT transport

Any reliable channel works, including a vendor's existing file-transfer characteristic. Where
none exists, this profile is enough:

| | UUID |
| :--- | :--- |
| Service | `f4ac0001-eda5-4db0-a339-a6787d1f42f4` |
| Control (write with response, notify) | `f4ac0002-eda5-4db0-a339-a6787d1f42f4` |
| Data (write without response) | `f4ac0003-eda5-4db0-a339-a6787d1f42f4` |

1. Phone writes `BEGIN` to Control: `01 | total_len u16 | crc u16`. The CRC is the payload's own
   trailer value, repeated so the watch can reject a transfer before storing it.
2. Phone writes the payload to Data in chunks of `1 + n` bytes: a `u8` sequence number starting
   at 0, then up to `ATT_MTU − 4` payload bytes. With the minimum MTU of 23 that is 19 bytes per
   chunk, so 30 days take 27 writes.
3. Phone writes `COMMIT` (`02`) to Control.
4. Watch runs `pkble_validate()` over the reassembled bytes and notifies Control with
   `00` (accepted) or `FF` (rejected: length, sequence or CRC). It replaces the stored table
   only on success, so a failed transfer leaves the previous table usable.

## 7. Host responsibilities

- **Refresh cadence.** Send 30 days and refresh weekly; the watch then always holds at least
  three weeks of margin if the phone goes missing.
- **Time zone and DST.** The table is computed for one UTC offset. When the offset changes
  (travel, daylight saving) regenerate and resend. The header carries `utc_offset_min` so the
  watch can detect a mismatch with its own RTC zone and show "sync needed".
- **Location.** Sunrise shifts by roughly four minutes per degree of longitude. Regenerate when
  the user moves more than about 50 km.
- **Strings.** Names are not in the payload. The watch needs 12 masa, 2 paksha, 16 tithi and
  27 nakshatra strings in its own font; `core-c/src/i18n_tables.c` has them in seven languages
  (about 10 KB of flash for all seven, about 1.5 KB for one).

## 8. Limits of this format

- Minute resolution. An instant within a minute of a transition may show either neighbour.
- Vrat flags follow the simple sunrise / sunset / moonrise rules listed in 2.3. Sampradaya-specific
  rules (for example Vaishnava Ekadashi with its Dashami-viddha exclusion) are not encoded.
- Latitudes where the Sun does not rise or set on some date cannot be packed; the generator
  returns `PANCHANG_ERR_POLAR`.
- `latitude_cdeg` and `longitude_cdeg` are informational (0.01° ≈ 1 km). The table itself was
  computed from the full-precision coordinates.
