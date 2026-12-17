#!/usr/bin/env python3
"""Generate softened PS-ADPCM VAG data for the weak-Shadow flee SE (bank=1, set=3, seq=9)."""

import argparse
from hashlib import sha256
import math
from pathlib import Path
import struct
import wave

ORIG_VAG_SHA256 = '3b74cdc4c8bd2d4b436cac7db75a03353a72d135c52c031135fdf27e612a5887'
ORIG_VAG_OFFSET = 0x178F9C
ORIG_VAG_SIZE = 11296
SAMPLE_RATE = 22050
BLOCK = 2048

FILTERS = (
    (0.0, 0.0),
    (60.0 / 64.0, 0.0),
    (115.0 / 64.0, -52.0 / 64.0),
    (98.0 / 64.0, -55.0 / 64.0),
    (122.0 / 64.0, -60.0 / 64.0),
)


def align(value, boundary):
    return (value + boundary - 1) & -boundary


def find_iso_file(iso_f, path_parts):
    iso_f.seek(16 * BLOCK)
    pvd = iso_f.read(BLOCK)
    if pvd[:7] != b'\x01CD001\x01':
        raise ValueError('Invalid ISO9660 primary volume descriptor')
    rec = pvd[156:190]
    for part in path_parts:
        if (rec[25] & 2) == 0:
            raise ValueError(f'Expected directory before {part!r}')
        lba = struct.unpack_from('<I', rec, 2)[0]
        size = struct.unpack_from('<I', rec, 10)[0]
        iso_f.seek(lba * BLOCK)
        directory = iso_f.read(size)
        pos = 0
        found = None
        while pos < len(directory):
            rec_len = directory[pos]
            if rec_len == 0:
                pos = align(pos + 1, BLOCK)
                continue
            entry = directory[pos:pos + rec_len]
            name_len = entry[32]
            name = entry[33:33 + name_len].split(b';', 1)[0]
            if name == part:
                found = entry
                break
            pos += rec_len
        if found is None:
            raise FileNotFoundError(f'ISO9660 entry not found: {part!r}')
        rec = found
    lba = struct.unpack_from('<I', rec, 2)[0]
    size = struct.unpack_from('<I', rec, 10)[0]
    return lba * BLOCK, size


def read_utf_val(data, pos, ctype, get_str, data_base):
    if ctype in (0, 1):
        return data[pos], pos + 1
    if ctype in (2, 3):
        return struct.unpack_from('>H', data, pos)[0], pos + 2
    if ctype in (4, 5):
        return struct.unpack_from('>I', data, pos)[0], pos + 4
    if ctype in (6, 7):
        return struct.unpack_from('>Q', data, pos)[0], pos + 8
    if ctype == 8:
        return struct.unpack_from('>f', data, pos)[0], pos + 4
    if ctype == 10:
        return get_str(struct.unpack_from('>I', data, pos)[0]), pos + 4
    if ctype == 11:
        off, sz = struct.unpack_from('>II', data, pos)
        return data[data_base + off:data_base + off + sz], pos + 8
    raise ValueError(f'Unsupported @UTF column type: {ctype}')


def read_utf(data, offset=0):
    if data[offset:offset + 4] != b'@UTF':
        raise ValueError('Expected @UTF table')
    rows_off = struct.unpack_from('>I', data, offset + 8)[0] + 8
    str_off = struct.unpack_from('>I', data, offset + 12)[0] + 8
    data_off = struct.unpack_from('>I', data, offset + 16)[0] + 8
    num_cols = struct.unpack_from('>H', data, offset + 24)[0]
    row_len = struct.unpack_from('>H', data, offset + 26)[0]
    num_rows = struct.unpack_from('>I', data, offset + 28)[0]

    def get_str(o):
        end = data.index(b'\x00', offset + str_off + o)
        return data[offset + str_off + o:end].decode('utf-8', errors='replace')

    cols = []
    pos = offset + 32
    for _ in range(num_cols):
        flags = data[pos]
        pos += 1
        cname = get_str(struct.unpack_from('>I', data, pos)[0])
        pos += 4
        storage = flags & 0xF0
        ctype = flags & 0x0F
        const_val = None
        if storage == 0x30:
            const_val, pos = read_utf_val(data, pos, ctype, get_str, offset + data_off)
        cols.append((cname, storage, ctype, const_val))

    rows = []
    for r in range(num_rows):
        rpos = offset + rows_off + r * row_len
        row = {}
        for cname, storage, ctype, const_val in cols:
            if storage == 0x30:
                row[cname] = const_val
            elif storage == 0x50:
                row[cname], rpos = read_utf_val(data, rpos, ctype, get_str, offset + data_off)
            else:
                row[cname] = None
        rows.append(row)
    return rows


def decompress_crilayla(src):
    if src[:8] != b'CRILAYLA':
        raise ValueError('Expected CRILAYLA header')
    uncomp_size, header_off = struct.unpack_from('<II', src, 8)
    raw_hdr = src[16 + header_off:16 + header_off + 0x100]
    out = bytearray(0x100 + uncomp_size)
    out[:0x100] = raw_hdr
    in_pos = 16 + header_off - 1
    bit_buf = 0
    bit_cnt = 0

    def get_bits(n):
        nonlocal in_pos, bit_buf, bit_cnt
        res = 0
        while n > 0:
            if bit_cnt == 0:
                bit_buf = src[in_pos]
                in_pos -= 1
                bit_cnt = 8
            take = min(n, bit_cnt)
            shift = bit_cnt - take
            res = (res << take) | ((bit_buf >> shift) & ((1 << take) - 1))
            bit_cnt -= take
            n -= take
        return res

    out_end = 0x100 + uncomp_size
    written = 0
    vle_lens = (2, 3, 5, 8)
    while written < uncomp_size:
        if get_bits(1) == 0:
            written += 1
            out[out_end - written] = get_bits(8)
        else:
            back = get_bits(13) + 3
            length = 3
            for bits in vle_lens:
                v = get_bits(bits)
                length += v
                if v != (1 << bits) - 1:
                    break
            else:
                while True:
                    v = get_bits(8)
                    length += v
                    if v != 255:
                        break
            for _ in range(length):
                written += 1
                out[out_end - written] = out[out_end - written + back]
    return bytes(out)


def extract_orig_vag(iso_path):
    with iso_path.open('rb') as iso_f:
        cpk_off, _ = find_iso_file(iso_f, (b'PSP_GAME', b'USRDIR', b'umd0.cpk'))
        iso_f.seek(cpk_off)
        cpk_hdr = iso_f.read(0x1000)
        if cpk_hdr[:4] != b'CPK ':
            raise ValueError('Invalid CPK header')
        info = read_utf(cpk_hdr, 0x10)[0]
        toc_off = info['TocOffset']
        toc_sz = info['TocSize']
        iso_f.seek(cpk_off + toc_off)
        toc_data = iso_f.read(toc_sz)
        if toc_data[:4] != b'TOC ':
            raise ValueError('Invalid CPK TOC header')
        trows = read_utf(toc_data, 0x10)
        init_entry = next(
            (r for r in trows if r.get('DirName') == 'data' and r.get('FileName') == 'init.bin'),
            None,
        )
        if init_entry is None:
            raise FileNotFoundError('data/init.bin not found in umd0.cpk')
        iso_f.seek(cpk_off + toc_off + init_entry['FileOffset'])
        comp = iso_f.read(init_entry['FileSize'])

    init_bin = decompress_crilayla(comp)
    vag = init_bin[ORIG_VAG_OFFSET:ORIG_VAG_OFFSET + ORIG_VAG_SIZE]
    if len(vag) != ORIG_VAG_SIZE or vag[0:4] != b'VAGp':
        raise ValueError('Extracted 0309 VAG header mismatch')
    if struct.unpack_from('>I', vag, 0x10)[0] != SAMPLE_RATE:
        raise ValueError('Extracted 0309 VAG sample rate mismatch')
    if vag[0x20:0x24] != b'0309':
        raise ValueError('Extracted 0309 VAG name mismatch')
    digest = sha256(vag).hexdigest()
    if digest != ORIG_VAG_SHA256:
        raise ValueError(f'Extracted 0309 VAG SHA-256 mismatch: {digest}')
    return vag


def decode_vag_body(body):
    pcm = []
    s1 = 0.0
    s2 = 0.0
    for off in range(0, len(body) - 15, 16):
        b0 = body[off]
        b1 = body[off + 1]
        predict = (b0 >> 4) & 0xF
        shift = b0 & 0xF
        if predict >= len(FILTERS):
            predict = 0
        if b1 == 7:
            break
        f0, f1 = FILTERS[predict]
        for j in range(14):
            byte = body[off + 2 + j]
            for nib in (byte & 0xF, (byte >> 4) & 0xF):
                if nib & 8:
                    nib -= 16
                sample = float((nib << 12) >> shift) + s1 * f0 + s2 * f1
                s2 = s1
                s1 = sample
                pcm.append(max(-32768, min(32767, int(round(sample)))))
    return pcm


def resample_pitch(samples, rate_ratio):
    n_in = len(samples)
    n_out = int(round(n_in / rate_ratio))
    out = []
    for i in range(n_out):
        pos = i * rate_ratio
        idx = int(pos)
        frac = pos - idx
        s0 = samples[idx] if idx < n_in else 0.0
        s1 = samples[idx + 1] if (idx + 1) < n_in else s0
        out.append(s0 + (s1 - s0) * frac)
    return out[:n_in]


def biquad_lowpass(samples, cutoff_hz, sr=SAMPLE_RATE, q=0.70710678):
    w0 = 2.0 * math.pi * cutoff_hz / sr
    cos_w0 = math.cos(w0)
    alpha = math.sin(w0) / (2.0 * q)
    b0 = (1.0 - cos_w0) / 2.0
    b1 = 1.0 - cos_w0
    b2 = (1.0 - cos_w0) / 2.0
    a0 = 1.0 + alpha
    a1 = -2.0 * cos_w0
    a2 = 1.0 - alpha

    b0 /= a0
    b1 /= a0
    b2 /= a0
    a1 /= a0
    a2 /= a0

    x1 = x2 = y1 = y2 = 0.0
    out = []
    for x in samples:
        y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2 = x1
        x1 = x
        y2 = y1
        y1 = y
        out.append(y)
    return out


def two_stage_lpf(samples, cutoff_hz, sr=SAMPLE_RATE):
    return biquad_lowpass(biquad_lowpass(samples, cutoff_hz, sr), cutoff_hz, sr)


def apply_fades(samples, fade_in_ms, fade_out_ms, sr=SAMPLE_RATE):
    out = list(samples)
    n = len(out)
    fi = min(n, int(sr * fade_in_ms / 1000.0))
    fo = min(n, int(sr * fade_out_ms / 1000.0))
    for i in range(fi):
        out[i] *= 0.5 * (1.0 - math.cos(math.pi * i / fi))
    for i in range(fo):
        idx = n - 1 - i
        out[idx] *= 0.5 * (1.0 - math.cos(math.pi * i / fo))
    return out


def normalize_peak(samples, target_ratio):
    peak = max((abs(x) for x in samples), default=0.0)
    if peak <= 0.0:
        return list(samples)
    scale = (32767.0 * target_ratio) / peak
    return [x * scale for x in samples]


def process_deep_variant(orig_pcm):
    sig = resample_pitch([float(x) for x in orig_pcm], 0.68)
    sig = two_stage_lpf(sig, 1300.0)
    sig = apply_fades(sig, 20.0, 30.0)
    sig = normalize_peak(sig, 0.98)
    return [max(-32768, min(32767, int(round(x)))) for x in sig]


def encode_vag_body(pcm):
    padded = list(pcm)
    rem = len(padded) % 28
    if rem:
        padded.extend([0] * (28 - rem))

    n_blocks = len(padded) // 28
    out = bytearray()
    s1 = 0.0
    s2 = 0.0

    for b in range(n_blocks):
        chunk = padded[b * 28:(b + 1) * 28]
        best_err = float('inf')
        best_pack = None

        for predict in range(len(FILTERS)):
            f0, f1 = FILTERS[predict]
            for shift in range(13):
                cs1 = s1
                cs2 = s2
                err = 0.0
                nibs = []
                scale = (1 << shift) / 4096.0
                for target in chunk:
                    pred = cs1 * f0 + cs2 * f1
                    q = int(round((target - pred) * scale))
                    if q < -8:
                        q = -8
                    elif q > 7:
                        q = 7
                    rec = float((q << 12) >> shift) + pred
                    diff = target - rec
                    err += diff * diff
                    if err >= best_err:
                        break
                    cs2 = cs1
                    cs1 = rec
                    nibs.append(q & 0xF)
                if len(nibs) == 28 and err < best_err:
                    best_err = err
                    best_pack = (predict, shift, nibs, cs1, cs2)

        predict, shift, nibs, s1, s2 = best_pack
        flags = 1 if b == (n_blocks - 1) else 0
        out.append(((predict & 0xF) << 4) | (shift & 0xF))
        out.append(flags)
        for j in range(14):
            out.append(nibs[2 * j] | (nibs[2 * j + 1] << 4))

    out.extend(bytes([0x00, 0x07] + [0x77] * 14))
    return bytes(out)


def verify_encoded_vag(ref_pcm, adpcm_body):
    if not adpcm_body or (len(adpcm_body) % 16) != 0:
        raise ValueError('Encoded VAG body must be non-empty and 16-byte aligned')
    decoded = decode_vag_body(adpcm_body)
    if len(decoded) < len(ref_pcm):
        raise ValueError('Decoded VAG shorter than reference PCM')
    decoded_trimmed = decoded[:len(ref_pcm)]
    peak_ratio = max(abs(x) for x in decoded_trimmed) / 32767.0
    if not (0.90 <= peak_ratio <= 1.00):
        raise ValueError(f'Unexpected decoded peak ratio: {peak_ratio:.4f}')
    sig_pow = sum(x * x for x in ref_pcm)
    err_pow = sum((a - b) * (a - b) for a, b in zip(ref_pcm, decoded_trimmed))
    snr_db = 10.0 * math.log10(sig_pow / max(err_pow, 1e-9))
    if snr_db <= 20.0:
        raise ValueError(f'PS-ADPCM round-trip SNR too low: {snr_db:.2f} dB')
    return decoded_trimmed, peak_ratio, snr_db


def write_wav(path, pcm):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), 'wb') as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(struct.pack(f'<{len(pcm)}h', *pcm))


def write_asm_inc(path, adpcm_body):
    path.parent.mkdir(parents=True, exist_ok=True)
    lines = [
        f'/* Auto-generated by tools/gen_shadow_flee_se.py ({len(adpcm_body)} bytes). */',
        f'.equ P3P_SHADOW_FLEE_SE_VAG_SIZE, {len(adpcm_body)}',
        '.p2align 4',
        '.globl p3p_shadow_flee_se_vag_data',
        'p3p_shadow_flee_se_vag_data:',
    ]
    for off in range(0, len(adpcm_body), 16):
        chunk = adpcm_body[off:off + 16]
        lines.append('    .byte ' + ', '.join(f'0x{b:02x}' for b in chunk))
    path.write_text('\n'.join(lines) + '\n', encoding='ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--iso', type=Path, default=Path('build/xdelta-verify/original.iso'))
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--wav', type=Path)
    args = parser.parse_args()

    orig_vag = extract_orig_vag(args.iso)
    orig_pcm = decode_vag_body(orig_vag[48:])
    deep_pcm = process_deep_variant(orig_pcm)
    adpcm_body = encode_vag_body(deep_pcm)
    decoded_pcm, peak_ratio, snr_db = verify_encoded_vag(deep_pcm, adpcm_body)
    write_asm_inc(args.output, adpcm_body)
    if args.wav is not None:
        write_wav(args.wav, decoded_pcm)
    print(
        f'Generated {args.output}: {len(adpcm_body)} bytes '
        f'(peak={peak_ratio * 100:.1f}%, SNR={snr_db:.2f} dB)'
    )


if __name__ == '__main__':
    main()
