#pragma once

#include "../ir/IRSymbol.h"
#include <cstddef>
#include <optional>
#include <unordered_map>

namespace codegen
{

struct FrameLayout
{
  int frame_size_ = 16;
  std::optional<int> sret_ptr_offset_ = std::nullopt;
  std::unordered_map<int, int> alloca_data_offsets_; // alloca 出的 ptr_value 的value_id -> 数据区偏移
  std::unordered_map<int, int> value_offsets_;       // value_id -> SSA 槽偏移
  int phi_tmp_base_offset_ = 0;
  int discard_sret_offset_ = 0;
  std::size_t outgoing_arg_bytes_ = 0;
};

bool isCompoundType(ir::IRTypeId type_id, ir::Module &module);
bool isZeroSizedType(ir::IRTypeId type_id, ir::Module &module);
FrameLayout buildFrameLayout(const ir::Function &function, ir::Module &module);

} // namespace codegen
