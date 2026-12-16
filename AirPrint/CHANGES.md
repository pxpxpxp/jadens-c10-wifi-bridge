# 0.2.2

- Replaced the optional HTTP job-history page with static text. IPP and mDNS still provide printing and discovery.
- Added a desktop browser installer with separate 0.1.2 rollback and USB Wi-Fi setup.

# 0.2.1 beta
- Fixed empty IPP reply fields; those replies no longer call a zero-length copy with a null source.
- The C10 path binds only the observed USB interface and uses bulk OUT. Optional printer control probes and proprietary status polling no longer run.
- An interrupted USB page blocks further printing instead of assuming the printer input is clean. Power-cycle both the printer and Freenove to resume. This policy was exercised in a host unit test, not on actual C10 hardware.
- Bonjour advertising starts only after startup has successfully opened the IPP listening socket. Wi-Fi retries back off up to 32 seconds.
- Flash and rollback helpers fail closed if the checksum or 16 MB flash-size check fails.
- Full-size 4×6 and centered fit for Letter/A4/landscape are unchanged. No physical iPhone print or live USB recovery has been verified.
