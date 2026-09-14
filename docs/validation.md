# Validation and known limits

This project grew from hands-on tests of both Zectrix display variants. The
following observations are useful context, not certification of every board or
firmware build. Public source changes still need validation on the actual device.

| Area | Observed / remaining work |
| --- | --- |
| NOTE4 display | Upright, legible partial updates; grayscale landscape and shade strip verified |
| NOTE4C display | Upright pages and physical navigation verified; slow full refresh required |
| Buttons and wake | UP, DOWN and front OK worked; sleep/wake returned to Paperplane |
| NFC | A compatible phone opened a programmed link |
| NOTE4 speaker | Test chimes audible; volume behavior was investigated and adjusted |
| Microphone | Recording/export works, but faint audio and captured interference need further controlled testing |
| NOTE4C speaker | Remained very faint; unresolved |
| Wi-Fi weather | NOTE4 connected and rendered a device-fetched forecast |
| Memo durability | NOTE4 recording survived a physical sleep/wake cycle with byte-identical export |
| Battery-only use | Endurance and reconnect behavior need a longer unplugged test |

The public simulator provides repeatable software regressions. It intentionally
rejects unavailable microphone/audio operations, uses injected battery readings,
and does not emulate NFC or radio. No new hardware acceptance result is implied
by a simulator or CI pass.
