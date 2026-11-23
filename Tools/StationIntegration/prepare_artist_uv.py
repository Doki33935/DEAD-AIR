"""Extract UV0 triangle corners from the artist's FBXs for in-place transfer in UE."""
import argparse
from itertools import combinations
from pathlib import Path

from inspect_fbx import children, read_fbx


def field(node, name):
    return children(node, name)[0]['values'][0]


def extract(source, outputs):
    _, roots = read_fbx(source)
    objects = next(node for node in roots if node['name'] == 'Objects')
    for mesh in children(objects, 'Geometry'):
        name = mesh['values'][1].split('\0', 1)[0]
        if name not in outputs:
            continue
        layer = children(mesh, 'LayerElementUV')[0]
        assert field(layer, 'MappingInformationType') == 'ByPolygonVertex', name
        assert field(layer, 'ReferenceInformationType') == 'IndexToDirect', name
        coords = field(mesh, 'Vertices')
        indices = field(mesh, 'PolygonVertexIndex')
        uv = field(layer, 'UV')
        uv_indices = field(layer, 'UVIndex')
        assert len(indices) == len(uv_indices), name
        target = source.parent / (outputs[name] + '.tsv')
        polygon = []
        count = 0
        with target.open('w', encoding='ascii') as stream:
            for index, uv_index in zip(indices, uv_indices):
                vertex = -1 - index if index < 0 else index
                x, y, z = coords[3 * vertex:3 * vertex + 3]
                u, v = uv[2 * uv_index:2 * uv_index + 2]
                polygon.append((x, -y, z, u, 1.0 - v))
                if index >= 0:
                    continue
                # Include both quad diagonals, since the runtime mesh was triangulated earlier.
                for triangle in combinations(polygon, 3):
                    stream.write('\t'.join(str(value) for corner in triangle for value in corner) + '\n')
                    count += 1
                polygon.clear()
        assert not polygon and count, name
        print(target.name, count)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sources', type=Path)
    args = parser.parse_args()
    extract(args.sources / 'stol.fbx', {'SM_Стол2_54910a': 'DeskAtlas'})
    extract(args.sources / 'computer.fbx', {'SM_television_2_32fe98': 'MonitorAtlas'})
    extract(args.sources / 'RadioFixed.fbx', {
        'Частота': 'FrequencyAtlas', 'Усиления': 'GainAtlas',
        'Громкость': 'VolumeAtlas', 'Кнопка_выключения': 'PowerAtlas',
    })
