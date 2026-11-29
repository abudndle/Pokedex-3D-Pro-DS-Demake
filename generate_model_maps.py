import struct

# Create species_map.p3sm
# P3SM: magic(4) + version(2) + count(2) + 649 * uint16(2) = 1306 bytes
# Map all 649 species to valid model resources (0-729)
# Use identity mapping for species 0-648, and map remaining to 0
ids = [0xffff] * 649

# Map all species 0-648 to resources 0-648 (730 preview models available: 0-729)
for i in range(649):
    if i <= 729:
        ids[i] = i
    else:
        ids[i] = 0  # fallback to resource 0

# But also keep the form map overrides for specific species
# The form map has: 150->150, 248->248, 249->249, 250->250, 386->386, 387,388,389, 493->493
# These are already covered by identity mapping

with open("nitrofs/models/species_map.p3sm", "wb") as f:
    f.write(struct.pack("<4sHH", b"P3SM", 1, 649))
    f.write(struct.pack("<649H", *ids))

print("Created species_map.p3sm with", sum(1 for x in ids if x != 0xffff), "valid entries")

# Create forms.p3fm (keep existing)
entries_fm = [
    (150, 1, 150),
    (248, 1, 248),
    (249, 1, 249),
    (250, 1, 250),
    (386, 1, 386),
    (386, 2, 387),
    (386, 3, 388),
    (386, 4, 389),
    (493, 1, 493),
]

with open("nitrofs/models/forms.p3fm", "wb") as f:
    f.write(struct.pack("<4sHH", b"P3FM", 1, len(entries_fm)))
    for species, form, resource in entries_fm:
        f.write(struct.pack("<HHH", species, form, resource))

print("Created forms.p3fm")

# Create form_names.p3fn (keep existing)
entries_fn = [
    (150, 1, b"Mega Mewtwo X"),
    (248, 1, b"Mega Tyranitar"),
    (249, 1, b"Shadow Lugia"),
    (250, 1, b"Sacred Ho-Oh"),
    (386, 1, b"Normal Form"),
    (386, 2, b"Attack Form"),
    (386, 3, b"Defense Form"),
    (386, 4, b"Speed Form"),
    (493, 1, b"Normal Form"),
]

with open("nitrofs/models/form_names.p3fn", "wb") as f:
    f.write(struct.pack("<4sHH", b"P3FN", 1, len(entries_fn)))
    for species, form, label in entries_fn:
        label_padded = label + b'\x00' * (24 - len(label))
        f.write(struct.pack("<HH", species, form))
        f.write(label_padded)

print("Created form_names.p3fn")