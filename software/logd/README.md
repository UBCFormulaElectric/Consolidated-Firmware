# logd

To test locally with vcan, first setup `vcan0`:

```{bash}
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set vcan0 mtu 72 # needed for FD frames
sudo ip link set up vcan0
```

Make a `tmp` directory, this will be gitignored already so you can use it for whatever local testing / scratchwork you like.
Then, run the logger with cargo:

```{bash}
cargo run -- -i vcan0 -o ./tmp
```

Send frames like so:

```{bash}
cansend vcan0 123#DEADBEEF # classical
cansend vcan0 123##0112233445566778899AABBCCDDEEFF # fd
```
