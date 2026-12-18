# ADR-0010: Pads are stable, sparse pin numbers

[日本語](0010-pin-numbering.ja.md)

- Status: Accepted

## Decision

CH32 pads are exposed by names such as `PA0` and `PB3`, with values of this form:

```c
pin = ((port + 2) << 5) | bit
```

So `PA0` is 64 and `PC13` is 141. 0-63 are invalid on generic boards.

Only product boards with Arduino-style numbers printed on them map 0-63 to pads, through the variant's table. The pad
names' values are the same on every board.

## Reasons

CH32 parts have several ports, and the exposed pads differ by package within one series. Dense numbering would change
the numbers and the variant per package, and there could be no `ANY` part. Embedding the port and the bit gives a
one-to-one match with the datasheet names, and the GPIO registers follow without a table.

The port gets 5 bits because pads above bit 15, such as PA23, exist. 0-63 are left free so that the numbers printed on
product boards never collide with the pad encoding.
