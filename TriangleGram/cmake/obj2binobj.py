import struct
import sys


def main():
    if len(sys.argv) != 3:
        sys.stderr.write('Usage: obj2binobj.py <input.obj> <output.binobj>\n')
        return 1

    positions = []
    uvs = []
    normals = []
    corners = []

    with open(sys.argv[1], 'r') as source:
        for line in source:
            parts = line.split()
            if not parts or parts[0].startswith('#'):
                continue
            tag = parts[0]
            if tag == 'v':
                positions += [float(parts[1]), float(parts[2]), float(parts[3])]
            elif tag == 'vt':
                uvs += [float(parts[1]), float(parts[2])]
            elif tag == 'vn':
                normals += [float(parts[1]), float(parts[2]), float(parts[3])]
            elif tag == 'f':
                face = []
                for vertex in parts[1:]:
                    fields = (vertex.split('/') + ['', ''])[:3]
                    face.append([
                        (int(fields[0]) - 1) if fields[0] else -1,
                        (int(fields[1]) - 1) if fields[1] else -1,
                        (int(fields[2]) - 1) if fields[2] else -1,
                    ])
                for i in range(1, len(face) - 1):
                    corners += [face[0], face[i], face[i + 1]]

    with open(sys.argv[2], 'wb') as out:
        out.write(struct.pack('>i', len(positions)))
        out.write(struct.pack('>%df' % len(positions), *positions))
        out.write(struct.pack('>i', len(uvs)))
        out.write(struct.pack('>%df' % len(uvs), *uvs))
        out.write(struct.pack('>i', len(normals)))
        out.write(struct.pack('>%df' % len(normals), *normals))
        out.write(struct.pack('>i', len(corners)))
        for corner in corners:
            out.write(struct.pack('>3i', corner[0], corner[1], corner[2]))

    return 0


if __name__ == '__main__':
    sys.exit(main())
