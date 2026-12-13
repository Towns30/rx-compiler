#include "IRSymbol.h"
#include <algorithm>

namespace ir
{

TypeLayout Module::getTypeLayout(IRTypeId ir_type_id)
{
  auto it = ir_type_id_to_type_layout_.find(ir_type_id);
  if (it != ir_type_id_to_type_layout_.end())
  {
    return it->second;
  }
  TypeLayout type_layout;
  IRType ir_type = ir_type_table_.getType(ir_type_id);
  if (auto *ir_struct_type = std::get_if<StructIRType>(&ir_type))
  {
    StructId struct_id = ir_struct_type->struct_id_;
    const std::vector<IRTypeId> &field_type_ids = structs_.at(struct_id).types_;
    for (IRTypeId field_ir_type_id : field_type_ids)
    {
      TypeLayout field_type_layout = getTypeLayout(field_ir_type_id);
      // 对齐此字段起始位置
      type_layout.size_ = (type_layout.size_ + field_type_layout.align_ - 1) /
                          field_type_layout.align_ * field_type_layout.align_;
      type_layout.field_offsets_.push_back(type_layout.size_);
      type_layout.size_ += field_type_layout.size_;
      type_layout.align_ =
          std::max(type_layout.align_, field_type_layout.align_);
    }
    type_layout.size_ = (type_layout.size_ + type_layout.align_ - 1) /
                        type_layout.align_ * type_layout.align_;
  }
  else if (auto *ir_array_type = std::get_if<ArrayIRType>(&ir_type))
  {
    TypeLayout element_type_layout =
        getTypeLayout(ir_array_type->element_type_id_);
    type_layout.align_ = element_type_layout.align_;
    type_layout.size_ = element_type_layout.size_ * ir_array_type->length_;
  }
  else if (std::get_if<VoidIRType>(&ir_type))
  {
    type_layout.align_ = 1;
    type_layout.size_ = 0;
  }
  else if (auto *ir_int_type = std::get_if<IntegerIRType>(&ir_type))
  {
    type_layout.align_ = (ir_int_type->bit_width_ + 7) / 8;
    type_layout.size_ = (ir_int_type->bit_width_ + 7) / 8;
  }
  else // pointer
  {
    type_layout.align_ = 4;
    type_layout.size_ = 4;
  }
  ir_type_id_to_type_layout_.emplace(ir_type_id, type_layout);
  return type_layout;
}

} // namespace ir
