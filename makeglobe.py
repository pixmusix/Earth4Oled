#!/usr/bin/env python3
"""
Outputs earth_mask.h and pixel_table.h
earth_mask is a packed bitmap of pixels representing the earth (1=land and 0=water)
pixel_table is a lookup for drawing the pixels as a globe and not a projection.
"""

import numpy as np
from global_land_mask import globe

MAP_WIDTH, MAP_HEIGHT       = 256, 128
SCREEN_WIDTH, SCREEN_HEIGHT = 128, 64
CENTER_X, CENTER_Y          = 64, 32
RADIUS                      = 30
ROTATION_STEPS              = 256

print("Building land mask...")
mask = np.zeros((MAP_HEIGHT, MAP_WIDTH), dtype=np.uint8)
for row in range(MAP_HEIGHT):
    latitude_degrees = 90.0 - (row + 0.5) * (180.0 / MAP_HEIGHT)
    for col in range(MAP_WIDTH):
        longitude_degrees = -180.0 + (col + 0.5) * (360.0 / MAP_WIDTH)
        if globe.is_land(latitude_degrees, longitude_degrees):
            mask[row, col] = 1

packed = np.packbits(mask.flatten(), bitorder='big')
assert packed.size == MAP_WIDTH * MAP_HEIGHT // 8

print("Writing land mask to disk as a header file")
with open("earth_mask.h", "w") as f:
    f.write("#pragma once\n#include <stdint.h>\n\n")
    f.write(f"#define EARTH_MASK_W {MAP_WIDTH}\n")
    f.write(f"#define EARTH_MASK_H {MAP_HEIGHT}\n\n")

    f.write(f"static const uint8_t earth_mask[{packed.size}] = {{\n    ")
    for i, b in enumerate(packed):
        f.write(f"0x{b:02x},")
        f.write("\n    " if (i + 1) % 16 == 0 else " ")
    f.write("\n};\n")

print("Building pixel table")
entries = []
radius_squared = pow(RADIUS, 2)
for screen_y in range(SCREEN_HEIGHT):
    for screen_x in range(SCREEN_WIDTH):
        offset_x = screen_x - CENTER_X
        offset_y = screen_y - CENTER_Y
        offset_squared = pow(offset_x, 2) + pow(offset_y, 2)
        if offset_squared > radius_squared:
            continue

        normalized_x = offset_x / RADIUS
        normalized_y = offset_y / RADIUS
        normalized_z_squared = max(0.0, 1.0 - (pow(normalized_x, 2) + pow(normalized_y, 2)))
        normalized_z = np.sqrt(normalized_z_squared)

        x_coord_sphere = normalized_x
        y_coord_sphere = -normalized_y
        z_coord_sphere = normalized_z

        latitude_radians  = np.arcsin(np.clip(y_coord_sphere, -1.0, 1.0))
        longitude_radians = np.arctan2(x_coord_sphere, z_coord_sphere)

        latitude = int(np.floor((np.pi / 2 - latitude_radians) / np.pi * MAP_HEIGHT))
        latitude = max(0, min(MAP_HEIGHT - 1, latitude))

        longitude_range_normalized = (longitude_radians + np.pi) / (2 * np.pi)
        longitude_scaled = int(np.floor(longitude_range_normalized * MAP_WIDTH))
        longitude = longitude_scaled & (MAP_WIDTH - 1)

        entries.append((screen_x, screen_y, latitude, longitude))

print(f"Pixel table entries: {len(entries)}")

print("Writing pixel lookup to disk as header file")
with open("pixel_table.h", "w") as f:
    f.write("#pragma once\n#include <stdint.h>\n\n")
    f.write(f"#define PIXEL_TABLE_LEN {len(entries)}\n\n")
    f.write("typedef struct {\n")
    f.write("    uint8_t screen_x;\n")
    f.write("    uint8_t screen_y;\n")
    f.write("    uint8_t latitude;\n")
    f.write("    uint8_t longitude;\n")
    f.write("} globe_pixel_t;\n\n")

    f.write(f"static const globe_pixel_t pixel_table[{len(entries)}] = {{\n")
    for screen_x, screen_y, latitude, longitude in entries:
        f.write(f"    {{{screen_x:3d}, {screen_y:3d}, {latitude:3d}, {longitude:3d}}},\n")
    f.write("};\n")

print("Done.")
print(f"  earth_mask.h   : {packed.size} bytes")
print(f"  pixel_table.h  : {len(entries) * 4} bytes")
