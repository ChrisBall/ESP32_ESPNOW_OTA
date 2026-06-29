import sys
import os

if len(sys.argv) < 2:
    print("Usage: python convert_firmware.py <path_to_firmware.bin>")
    sys.exit(1)

bin_path = sys.argv[1]

if not os.path.exists(bin_path):
    print(f"Error: file not found: {bin_path}")
    sys.exit(1)

with open(bin_path, 'rb') as f:
    data = f.read()

out_path = os.path.join(os.path.dirname(bin_path), "firmware_data.h")

with open(out_path, 'w') as f:
    f.write("#pragma once\n")
    f.write("#include <Arduino.h>\n\n")
    f.write(f"const uint32_t FIRMWARE_SIZE = {len(data)};\n\n")
    f.write("const uint8_t FIRMWARE[] = {\n  ")
    hex_values = [f"0x{b:02X}" for b in data]
    # 16 bytes per line for readability
    for i, val in enumerate(hex_values):
        f.write(val)
        if i < len(hex_values) - 1:
            f.write(", ")
        if (i + 1) % 16 == 0:
            f.write("\n  ")
    f.write("\n};\n")

print(f"Done! {len(data)} bytes -> {out_path}")