#ifndef MB64_OBJECT_FIELDS_H
#define MB64_OBJECT_FIELDS_H

#include "object_fields.h"

/* MB64 aliases for otherwise-unused or behavior-local Object raw-data slots. */
#define /*0x148*/ oMb64AuthoredType                 OBJECT_FIELD_S32(0x30)
#define /*0x1A8*/ oMb64AuthoredImbue                OBJECT_FIELD_S32(0x48)
#define /*0x1A8*/ oImbue                            oMb64AuthoredImbue
#define /*0x110*/ oMb64PokeyQuicksandDepth          OBJECT_FIELD_F32(0x22)
#define /*0x110*/ oMb64CrabletQuicksandDepth        OBJECT_FIELD_F32(0x22)
#define /*0x088*/ oMb64MotosAnchorAction            OBJECT_FIELD_S32(0x00)
#define /*0x100*/ oMb64MotosEscapeActions           OBJECT_FIELD_S32(0x1E)
#define /*0x0F4*/ oMb64ShowrunnerSpikeAttacksLeft   OBJECT_FIELD_S32(0x1B)
#define /*0x0F8*/ oMb64ShowrunnerSpikeClose         OBJECT_FIELD_S16(0x1C, 0)
#define /*0x0FA*/ oMb64ShowrunnerSpikeLockedAngle   OBJECT_FIELD_S16(0x1C, 1)
#define /*0x0FC*/ oMb64ShowrunnerTennisBool         OBJECT_FIELD_S32(0x1D)
#define /*0x100*/ oMb64ShowrunnerSpikeX             OBJECT_FIELD_F32(0x1E)
#define /*0x104*/ oMb64ShowrunnerSpikeY             OBJECT_FIELD_F32(0x1F)
#define /*0x108*/ oMb64ShowrunnerSpikeZ             OBJECT_FIELD_F32(0x20)
#define /*0x0F4*/ oWoodPlatAbovePlatform            OBJECT_FIELD_OBJ(0x1C)
#define /*0x0F8*/ oWoodPlatIsStacked                OBJECT_FIELD_S32(0x1D)

#endif /* MB64_OBJECT_FIELDS_H */
