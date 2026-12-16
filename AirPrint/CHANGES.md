# JADENS C10 AirPrint 1.0

- New C10-shaped 128×128 transparent printer icon, advertised through IPP.
- The printer is advertised as **JADENS C10 AirPrint**, without the previous suffix.
- The flash layout, print pipeline, Wi-Fi setup, and 4×6 behavior are unchanged.
- Retains the 0.2.2 status-page hardening and the original 0.1.2 Wi-Fi bridge rollback.

The project owner reported 0.2.2 working on one physical setup. This 1.0 build
passed a firmware rebuild and host simulations; it has not been retested on the
physical board. Apple clients may display a cached or generic icon. If the
old queue doesn’t follow the updated printer name, add the newly named printer
before deleting the old queue. Use only on a trusted LAN.
