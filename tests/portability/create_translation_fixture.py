from pathlib import Path
import struct
import sys

destination = Path(sys.argv[1])

messages = {
    b"": (
        b"Content-Type: text/plain; charset=UTF-8\n"
        b"Language: de\n"
        b"Plural-Forms: nplurals=2; plural=(n != 1);\n"
    ),
    b"Hello": b"Hallo",
    b"menu\x04Open": b"\xc3\x96ffnen",
    b"{n} file\x00{n} files":
        b"{n} Datei\x00{n} Dateien",
}

keys = sorted(messages)
count = len(keys)

originals = bytearray()
translations = bytearray()
original_table = []
translation_table = []

original_offset = 28 + count * 16

for key in keys:
    original_table.append(
        (len(key), original_offset + len(originals))
    )
    originals.extend(key + b"\x00")

translation_offset = original_offset + len(originals)

for key in keys:
    value = messages[key]
    translation_table.append(
        (len(value), translation_offset + len(translations))
    )
    translations.extend(value + b"\x00")

data = struct.pack(
    "<7I", 0x950412DE, 0, count,
    28, 28 + count * 8, 0, 0
)

for length, offset in original_table + translation_table:
    data += struct.pack("<2I", length, offset)

data += originals + translations

destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_bytes(data)

print("Created translation catalog:", destination)
