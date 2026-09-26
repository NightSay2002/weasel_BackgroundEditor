"""Generate a reproducible single-Han-character prediction database."""
import argparse
from collections import defaultdict
from pathlib import Path
import subprocess

def han(char):
    c = ord(char)
    return c == 0x3007 or 0x3400 <= c <= 0x9FFF or 0xF900 <= c <= 0xFAFF or 0x20000 <= c <= 0x323AF

def build(source, output, builder, opencc, config, boosts=None):
    normalized = subprocess.run([str(opencc), '-c', str(config)],
                                input=source.read_bytes(), stdout=subprocess.PIPE, check=True).stdout
    scores = defaultdict(lambda: defaultdict(int))
    for line in normalized.decode('utf-8-sig').splitlines():
        fields = line.split('\t')
        if len(fields) != 2 or not fields[1].isdigit():
            continue
        word, count = fields[0], int(fields[1])
        if count <= 0 or len(word) < 2 or not all(map(han, word)):
            continue
        for end in range(1, len(word)):
            for length in range(1, min(end, 3) + 1):
                scores[word[end-length:end]][word[end]] += count
    if boosts:
        for line in boosts.read_text(encoding='utf-8').splitlines():
            if not line or line.startswith('#'):
                continue
            context, char, weight = line.split('\t')
            if not (1 <= len(context) <= 3 and len(char) == 1 and
                    all(map(han, context + char)) and int(weight) > 0):
                raise ValueError(f'Invalid ranking boost: {line!r}')
            scores[context][char] += int(weight)
    output.parent.mkdir(parents=True, exist_ok=True)
    data = output.with_suffix('.tsv')
    with data.open('w', encoding='utf-8', newline='\n') as stream:
        for context, candidates in sorted(scores.items()):
            ranked = sorted(candidates.items(), key=lambda item: (-item[1], item[0]))[:7]
            for char, count in ranked:
                stream.write(f'{context}\t{char}\t{min(count, 2147483647)}\n')
    with data.open('rb') as stream:
        subprocess.run([str(builder), str(output)], stdin=stream, check=True)
    print(f'{len(scores)} contexts -> {output}')
    for context in ['香', '香港', '我', '唔']:
        print(context, sorted(scores[context].items(), key=lambda p: -p[1])[:7])

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    for name in ['source', 'output', 'builder', 'opencc', 'config']:
        p.add_argument('--' + name, type=Path, required=True)
    p.add_argument('--boosts', type=Path)
    a = p.parse_args()
    build(a.source, a.output, a.builder, a.opencc, a.config, a.boosts)
