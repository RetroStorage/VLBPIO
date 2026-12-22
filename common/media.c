/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * media.c - what kind of device an IDENTIFY DEVICE block describes.
 * Used by IDETEST and probe.c, included as source.
 *
 *   media_kind(id, &flash)  returns the Media text and sets 'flash' when
 *                           the device has no heads to move.
 *
 * Checked in this order:
 *   SD card (adapter)  the model name holds SINTECHI, FC1307, SD2CF,
 *                      SD/MMC or CARD READER: an SD-to-IDE/CF adapter
 *   CompactFlash       word 0 = 848Ah (the CompactFlash Association
 *                      signature) or 044Ah (some True IDE cards), or bits
 *                      15 and 6 both set, or the CFA feature set (word 83
 *                      bit 2)
 *   SATA-SSD,          word 76 (Serial ATA capabilities) is neither 0000h
 *   SATA-Disk          nor FFFFh: a SATA drive behind a bridge. SSD when
 *                      word 217 is 1 (non-rotating)
 *   SSD                word 217 is 1
 *   Removable          word 0 bit 7
 *   Disk               everything else, with the rpm when word 217 has it
 *                      (drives before ATA-8 leave it 0)
 */
#include <string.h>
#include <ctype.h>

static const char *media_kind(const unsigned *id, int *flash)
{
    static const char *sd[] = { "SINTECHI", "FC1307", "SD2CF", "SD/MMC", "CARD READER", 0 };
    static char m[28];
    char model[41];
    int i, rpm;

    for (i = 0; i < 20; i++) {
        model[2 * i]     = (char)toupper((id[27 + i] >> 8) & 0xFF);
        model[2 * i + 1] = (char)toupper(id[27 + i] & 0xFF);
    }
    model[40] = 0;
    rpm = id[217] >= 0x0401 && id[217] != 0xFFFF;

    *flash = 1;
    for (i = 0; sd[i]; i++) if (strstr(model, sd[i])) return "SD card (adapter)";
    if (id[0] == 0x848A || id[0] == 0x044A || (id[0] & 0x8040) == 0x8040 ||
        (id[83] & 0xC004) == 0x4004)
        return "CompactFlash";
    if (id[76] != 0x0000 && id[76] != 0xFFFF) {
        if (id[217] == 1) return "SATA-SSD";
        *flash = 0;
        if (rpm) { sprintf(m, "SATA-Disk, %u rpm", id[217]); return m; }
        return "SATA-Disk";
    }
    if (id[217] == 1) return "SSD";
    *flash = 0;
    if (id[0] & 0x80) return "Removable";
    if (rpm) { sprintf(m, "Disk, %u rpm", id[217]); return m; }
    return "Disk";
}
