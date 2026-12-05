// Compare the existing FBNeo donor's opcode stream with the independent
// cps2recomp cipher using the exact same verified MSHVSF parent ROM.
#include <cstdint>
#include <cstdio>
#include <vector>
#include "../../recomp/machine/cps2crypt.cpp"

namespace {
uint32_t crc(const uint8_t* bytes, size_t length) {
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < length; ++i) {
        c ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return ~c;
}
uint32_t word32(const std::vector<uint16_t>& words, size_t i) {
    return (uint32_t(words[i]) << 16) | words[i+1];
}
}
void CPS2ReferenceBoot(const uint8_t* rom, unsigned romLen,
                       const uint8_t* code, unsigned codeLen,
                       const uint8_t* key, unsigned keyLen) {
    FILE* out = std::fopen("cps2_boot_reference.log", "w");
    if (!out) return;
    std::fprintf(out, "ROM bytes=%X opcode bytes=%X key bytes=%X\n", romLen, codeLen, keyLen);
    if (!rom || !code || !key || romLen != 0x400000u ||
        codeLen < 8u || codeLen > romLen || (codeLen & 1u) || keyLen != 20u) {
        std::fprintf(out, "INVALID loaded program/key geometry\n");
        std::fclose(out);
        return;
    }
    static constexpr uint32_t expected[] = {
        0xb72dc199u,0x6ef799f9u,0x1a5de0cbu,0x959f3030u,
        0x7f915bdbu,0xc2813884u,0x3ba08818u,0xcf0dba98u
    };
    bool valid = true;
    for (unsigned i = 0; i < 8; ++i) {
        const uint32_t actual = crc(rom + i*0x80000u, 0x80000u);
        valid &= actual == expected[i];
        std::fprintf(out, "ROM%u CRC=%08X expected=%08X\n",i,actual,expected[i]);
    }
    const uint32_t keyCRC = crc(key, keyLen);
    valid &= keyCRC == 0x64660867u;
    std::fprintf(out, "key CRC=%08X expected=64660867\n",keyCRC);
    uint16_t decoded[10] = {};
    for (unsigned b = 0; b < 160; ++b) {
        const unsigned bit = (317u - b) % 160u;
        if ((key[bit/8] >> ((bit^7u)%8u)) & 1u)
            decoded[b/16] |= uint16_t(0x8000u >> (b%16u));
    }
    const uint32_t master[2] = {
        (uint32_t(decoded[0])<<16) | decoded[1],
        (uint32_t(decoded[2])<<16) | decoded[3]
    };
    const uint32_t upper = (((~uint32_t(decoded[9]) & 0x3ffu)<<14)|0x3fffu)+1u;
    const size_t count = codeLen/2;
    std::vector<uint16_t> input(count), reference(count), donor(count);
    for (size_t i = 0; i < count; ++i) {
        input[i] = uint16_t(rom[2*i] | (uint16_t(rom[2*i+1])<<8));
        donor[i] = uint16_t(code[2*i] | (uint16_t(code[2*i+1])<<8));
    }
    cps2recomp::DecryptProgram(input.data(),reference.data(),count,master,0,upper/2);
    size_t differences = 0, first = count;
    for (size_t i = 0; i < count; ++i)
        if (reference[i] != donor[i]) { if (first == count) first = i; ++differences; }
    std::fprintf(out, "raw CRCs=%s upper=%08X opcode differences=%zu first_byte=%08X\n",
        valid ? "PASS" : "FAIL",upper,differences,unsigned(first*2));
    std::fprintf(out, "reference reset SP=%08X PC=%08X donor SP=%08X PC=%08X\n",
        word32(reference,0),word32(reference,2),word32(donor,0),word32(donor,2));
    for (unsigned addr : {0u, 0x0be860u}) {
        std::fprintf(out,"code window %06X reference/donor:",addr);
        for (unsigned offset=0;offset<48 && (addr+offset)/2<count;offset+=2) {
            const size_t i=(addr+offset)/2;
            std::fprintf(out," %04X/%04X",unsigned(reference[i]),unsigned(donor[i]));
        }
        std::fputc('\n',out);
    }
    std::fclose(out);
}
