Sample | Input bytes | Archive bytes | Savings
---|---:|---:|---:
empty | 0 | 10 | n/a
one | 1 | 14 | -1300.000%
single symbol | 32768 | 17 | 99.948%
runs | 100000 | 4028 | 95.972%
all bytes | 32768 | 32781 | -0.040%
main.c | 6110 | 3951 | 35.336%
UTF-8 | 19200 | 9427 | 50.901%
random 1 MiB | 1048576 | 1048682 | -0.010%
mixed | 98304 | 36894 | 62.469%
short block | 32767 | 8218 | 74.920%
over boundary | 32769 | 6854 | 79.084%

Passed 51 byte-for-byte round trips, 105 malformed inputs and 2 overwrite checks.
