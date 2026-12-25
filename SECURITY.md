# Security Policy

This device types into the computer it is plugged into. Anyone who can change its macros can run commands on that computer.

## Supported versions

Only the latest version on the `main` branch receives fixes.

## Reporting a vulnerability

Please do not open a public issue. Use **Security → Report a vulnerability** on GitHub. Include the version, steps to reproduce and the impact. This is a volunteer project, so no response time is guaranteed.

## Protections

- Wi-Fi is off unless button 1 is held at power-up
- WPA2 access point and a separate web login, both with passwords you choose
- State-changing requests require POST and a CSRF token

## Known limitations

- The web UI uses plain HTTP; the Wi-Fi encryption is the only transport protection.
- There is no limit on failed login attempts.
- The serial protocol has no authentication: any program on the host that can open the port can change macros.
- Anyone with physical access can enter configuration mode (still needs the passwords) or reflash the device.
- Flash is not encrypted, so macros and passwords can be read from the hardware.

## Safe use

Use unique passwords, never commit `secrets.h`, do not share compiled binaries (they contain your passwords), and only plug the device into computers you are allowed to use.
