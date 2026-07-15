#include "behavior_table.h"
#include "mb64_behavior_data.h"

#define MB64_BEHAVIOR_ENTRY(name) \
    { (enum BehaviorId)id_bhvMb64##name, bhvMb64##name, "bhvMb64" #name },

static const struct BehaviorTableExtensionEntry sMb64BehaviorTable[] = {
    MB64_BEHAVIOR_LIST(MB64_BEHAVIOR_ENTRY)
};

#undef MB64_BEHAVIOR_ENTRY

void mb64_behavior_data_register(void) {
    behavior_table_register_extension(
        sMb64BehaviorTable,
        sizeof(sMb64BehaviorTable) / sizeof(sMb64BehaviorTable[0]));
}
