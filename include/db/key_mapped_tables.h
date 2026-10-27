#ifndef LONEMS_DB_KEY_MAPPED_TABLES_H_
#define LONEMS_DB_KEY_MAPPED_TABLES_H_

// T(Type, member, table, columns, placeholders), columns as in Columns().
#define LONEMS_KEY_MAPPED_TABLES(T)                                         \
  T(FuncKeyMappedRecord, func_key_mapped, "func_key_mapped",                \
    "layout, key_index, type, id", "?, ?, ?, ?")                            \
  T(QuickslotKeyMappedRecord, quickslot_key_mapped, "quickslot_key_mapped", \
    "slot, key_code", "?, ?")                                               \
  T(SingleMacroRecord, macro_sys_data, "macro_sys_data",                    \
    "seq, name, mute, skill1, skill2, skill3", "?, ?, ?, ?, ?, ?")          \
  T(PetConsumeItemRecord, pet_consume_items, "pet_consume_items",           \
    "consume_type, item_id", "?, ?")

#endif  // LONEMS_DB_KEY_MAPPED_TABLES_H_
