#include "FrameLayout.h"
#include <algorithm>

namespace codegen
{

bool isCompoundType(ir::IRTypeId type_id, ir::Module &module)
{
  ir::IRType ir_type = module.ir_type_table_.getType(type_id);
  return std::holds_alternative<ir::StructIRType>(ir_type) ||
         std::holds_alternative<ir::ArrayIRType>(ir_type);
}

bool isZeroSizedType(ir::IRTypeId type_id, ir::Module &module)
{
  return module.getTypeLayout(type_id).size_ == 0;
}

int allocSlot(std::size_t &used_bytes, std::size_t size, std::size_t align)
{
  used_bytes += size;
  used_bytes = (used_bytes + align - 1) / align * align;
  return -static_cast<int>(used_bytes);
}

void allocValueSlot(const ir::Value &value, ir::Module &module,
                    std::size_t &used_bytes, FrameLayout &frame)
{
  ir::TypeLayout layout = module.getTypeLayout(value.type_id_);
  if (layout.size_ == 0)
  {
    return;
  }
  frame.value_offsets_[value.value_id_] =
      allocSlot(used_bytes, layout.size_, layout.align_);
}

FrameLayout buildFrameLayout(const ir::Function &function, ir::Module &module)
{
  FrameLayout frame;
  std::size_t used_bytes = 8; // -4(s0) 存 ra，-8(s0) 存调用者的 s0
  // 看函数返回值是否是非空复合体
  if (isCompoundType(function.return_type_id_, module) &&
      !isZeroSizedType(function.return_type_id_, module))
  {
    frame.sret_ptr_offset_ = allocSlot(used_bytes, 4, 4);
  }
  // 给函数参数分配栈槽
  for (const ir::Value &arg : function.arg_values_)
  {
    allocValueSlot(arg, module, used_bytes, frame);
  }
  // phi中转站
  std::size_t max_phi_bytes = 0;
  // 留给调用函数返回非空复合体的栈空间
  std::size_t max_discard_sret_bytes = 0;
  // 遍历基本块
  for (const ir::BasicBlock &block : function.basic_blocks_)
  {
    std::size_t phi_count = 0;
    std::size_t phi_bytes = 0;

    for (const ir::Instruction &inst : block.instructions_)
    {
      // alloca需分配alloca栈空间和SSA Value栈空间
      if (const auto *alloca_inst = std::get_if<ir::AllocaInst>(&inst))
      {
        ir::TypeLayout data_layout = module.getTypeLayout(alloca_inst->type_id_);
        if (data_layout.size_ > 0)
        {
          frame.alloca_data_offsets_[alloca_inst->return_ptr_.value_id_] =
              allocSlot(used_bytes, data_layout.size_, data_layout.align_);
        }
        else
        {
          // 即使大小为0也需要一个位置
          frame.alloca_data_offsets_[alloca_inst->return_ptr_.value_id_] =
              -static_cast<int>(used_bytes);
        }
        allocValueSlot(alloca_inst->return_ptr_, module, used_bytes, frame);
      }
      else if (const auto *load_inst = std::get_if<ir::LoadInst>(&inst))
      {
        allocValueSlot(load_inst->return_value_, module, used_bytes, frame);
      }
      else if (const auto *bin_inst = std::get_if<ir::BinaryInst>(&inst))
      {
        allocValueSlot(bin_inst->return_value_, module, used_bytes, frame);
      }
      else if (const auto *cmp_inst = std::get_if<ir::CompareInst>(&inst))
      {
        allocValueSlot(cmp_inst->return_value_, module, used_bytes, frame);
      }
      else if (const auto *cast_inst = std::get_if<ir::CastInst>(&inst))
      {
        allocValueSlot(cast_inst->return_value_, module, used_bytes, frame);
      }
      else if (const auto *gep_inst = std::get_if<ir::GetElementPtrInst>(&inst))
      {
        allocValueSlot(gep_inst->return_ptr_, module, used_bytes, frame);
      }
      else if (const auto *phi_inst = std::get_if<ir::PhiInst>(&inst))
      {
        allocValueSlot(phi_inst->return_value_, module, used_bytes, frame);
        ir::TypeLayout phi_layout =
            module.getTypeLayout(phi_inst->return_value_.type_id_);
        // 更新基本块phi_tmp所占空间
        if (phi_layout.size_ > 0)
        {
          phi_bytes = (phi_bytes + phi_layout.align_ - 1) / phi_layout.align_ *
                      phi_layout.align_;
          phi_bytes += phi_layout.size_;
          phi_count++;
        }
      }
      else if (const auto *call_inst = std::get_if<ir::CallInst>(&inst))
      {
        if (call_inst->return_value_.has_value())
        {
          allocValueSlot(call_inst->return_value_.value(), module, used_bytes,
                         frame);
        }
        const bool has_sret =
            isCompoundType(call_inst->return_type_id_, module) &&
            !isZeroSizedType(call_inst->return_type_id_, module);
        // 调用了有非结构体返回值函数，但是没接收
        if (has_sret && !call_inst->return_value_.has_value())
        {
          ir::TypeLayout ret_layout =
              module.getTypeLayout(call_inst->return_type_id_);
          max_discard_sret_bytes =
              std::max(max_discard_sret_bytes, ret_layout.size_);
        }
        // 统计参数个数
        std::size_t machine_args = has_sret ? 1 : 0; // 是否需要传返回值地址
        for (const ir::Operand &arg : call_inst->arg_operands_)
        {
          if (!isZeroSizedType(ir::getOperandTypeId(arg), module))
          {
            machine_args++;
          }
        }
        if (machine_args > 8)
        {
          frame.outgoing_arg_bytes_ =
              std::max(frame.outgoing_arg_bytes_, (machine_args - 8) * 4);
        }
      }
    }
    if (phi_count >= 2) // 若有至少两个phi，就需要中转转
    {
      max_phi_bytes = std::max(max_phi_bytes, phi_bytes);
    }
  }
  // 分配phi_tmp栈空间
  if (max_phi_bytes > 0)
  {
    frame.phi_tmp_base_offset_ = allocSlot(used_bytes, max_phi_bytes, 4);
  }
  // 分配接受非空复合体返回值的栈空间
  if (max_discard_sret_bytes > 0)
  {
    frame.discard_sret_offset_ =
        allocSlot(used_bytes, max_discard_sret_bytes, 4);
  }
  // 对齐16byte
  std::size_t total_bytes = used_bytes + frame.outgoing_arg_bytes_;
  frame.frame_size_ = static_cast<int>((total_bytes + 15) / 16 * 16);

  return frame;
}

} // namespace codegen
