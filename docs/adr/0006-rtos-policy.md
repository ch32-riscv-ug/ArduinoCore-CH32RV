# ADR-0006: The core is bare metal and bundles no RTOS

[日本語](0006-rtos-policy.ja.md)

- Status: Accepted

## Decision

Every series uses the same bare-metal core; the core is not built on an RTOS. Whether there is an RTOS is not a board
menu either. When an RTOS is needed, it comes as a library / port separate from the core.

## Reasons

Some targets have 2 KB of RAM, where an RTOS cannot stay resident. Splitting the meaning of the core's time, interrupts
and synchronisation by whether there is an RTOS would mean maintaining two lines of implementation and compatibility. A
separate library costs nothing when unused, and users choose the kernel version and configuration.
