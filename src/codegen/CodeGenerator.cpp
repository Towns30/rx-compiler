#include "CodeGenerator.h"
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <variant>
#include <vector>

namespace codegen
{

void CodeGenerator::generateAsm(ir::Module &module, std::ostream &output)
{
  AsmEmitter emitter(output);
  emitter_ = &emitter;
  module_ = &module;
  label_counter_ = 0;
  // 汇编程序开头输出 .text
  emitter_->emitDirective(".text");
  // 按编号排序遍历，保证汇编输出顺序确定
  std::vector<FunctionId> func_ids;
  for (const auto &entry : module.functions_)
  {
    func_ids.push_back(entry.first);
  }
  std::sort(func_ids.begin(), func_ids.end()); // 排序
  // 遍历生成每个函数
  for (FunctionId func_id : func_ids)
  {
    const ir::Function &function = module.functions_.at(func_id);
    // 跳过声明
    if (function.basic_blocks_.empty())
    {
      continue;
    }
    emitFunction(function);
  }
}

void CodeGenerator::emitFunction(const ir::Function &function)
{
  current_func_id_ = function.func_id_;
  // 算函数占内存空间大小
  frame_ = buildFrameLayout(function, *module_);
  // global和label
  const std::string func_symbol = getFunctionSymbol(function.func_id_);
  emitter_->emitDirective(".globl " + func_symbol);
  emitter_->emitLabel(func_symbol);
  // 开栈帧，存ra, 调用者s0, 计算s0, sp
  emitAddImm("sp", "sp", -frame_.frame_size_);
  emitStoreOffset("ra", "sp", frame_.frame_size_ - 4, 4);
  emitStoreOffset("s0", "sp", frame_.frame_size_ - 8, 4);
  emitAddImm("s0", "sp", frame_.frame_size_);
  // 接收 sret指针与函数参数
  std::size_t machine_arg_idx = 0;
  if (frame_.sret_ptr_offset_.has_value())
  {
    emitStoreToS0("a0", frame_.sret_ptr_offset_.value(), 4);
    machine_arg_idx = 1;
  }
  // 将所有参数存到给其开好的栈内存中
  for (const ir::Value &arg : function.arg_values_)
  {
    // 参数大小和布局
    ir::TypeLayout layout = module_->getTypeLayout(arg.type_id_);
    if (layout.size_ == 0)
    {
      continue;
    }
    const int dst_offset = frame_.value_offsets_.at(arg.value_id_); // 目标栈内存位置
    if (isCompoundType(arg.type_id_, *module_)) // 如果是复合体，传的是地址，需要将给形参地址的内容拷贝到栈内存的目标地址
    {
      emitAddrFromS0("t3", dst_offset);
      if (machine_arg_idx < 8) // 前8（7）个参数，在寄存器里
      {
        emitMemCopy("t3", "a" + std::to_string(machine_arg_idx), layout.size_,
                    layout.align_);
      }
      else // 多余参数，先将参数的地址load到寄存器里
      {
        const int caller_arg_offset =
            static_cast<int>((machine_arg_idx - 8) * 4);
        emitLoadFromS0("t4", caller_arg_offset, 4);
        emitMemCopy("t3", "t4", layout.size_, layout.align_);
      }
    }
    else // 普通类型i1, i32, ptr
    {
      if (machine_arg_idx < 8) // 前8（7）个参数，直接store
      {
        emitStoreToS0("a" + std::to_string(machine_arg_idx), dst_offset,
                      layout.size_);
      }
      else // 多余参数，先load，再store
      {
        const int caller_arg_offset =
            static_cast<int>((machine_arg_idx - 8) * 4);
        emitLoadFromS0("t0", caller_arg_offset, layout.size_);
        emitStoreToS0("t0", dst_offset, layout.size_);
      }
    }
    machine_arg_idx++;
  }
  // 基本块label
  for (const ir::BasicBlock &block : function.basic_blocks_)
  {
    emitter_->emitLabel(getBlockLabel(function.func_id_, block.block_id_));
    for (const ir::Instruction &inst : block.instructions_)
    {
      emitInstruction(inst);
    }
  }
  // 函数结束label：恢复s0, ra, sp（现在的s0)
  emitter_->emitLabel(getEpilogueLabel(function.func_id_));
  emitter_->emitMv("t0", "s0");
  emitter_->emitLw("ra", -4, "t0");
  emitter_->emitLw("s0", -8, "t0");
  emitter_->emitMv("sp", "t0");
  emitter_->emitRet();
}

void CodeGenerator::emitInstruction(const ir::Instruction &inst)
{
  if (const auto *alloca_inst = std::get_if<ir::AllocaInst>(&inst))
  {
    emitAlloca(*alloca_inst);
  }
  else if (const auto *load_inst = std::get_if<ir::LoadInst>(&inst))
  {
    emitLoad(*load_inst);
  }
  else if (const auto *store_inst = std::get_if<ir::StoreInst>(&inst))
  {
    emitStore(*store_inst);
  }
  else if (const auto *bin_inst = std::get_if<ir::BinaryInst>(&inst))
  {
    emitBinary(*bin_inst);
  }
  else if (const auto *cmp_inst = std::get_if<ir::CompareInst>(&inst))
  {
    emitCompare(*cmp_inst);
  }
  else if (const auto *cast_inst = std::get_if<ir::CastInst>(&inst))
  {
    emitCast(*cast_inst);
  }
  else if (const auto *gep_inst = std::get_if<ir::GetElementPtrInst>(&inst))
  {
    emitGetElementPtr(*gep_inst);
  }
  else if (const auto *call_inst = std::get_if<ir::CallInst>(&inst))
  {
    emitCall(*call_inst);
  }
  else if (const auto *jump_inst = std::get_if<ir::JumpInst>(&inst))
  {
    emitJump(*jump_inst);
  }
  else if (const auto *branch_inst = std::get_if<ir::BranchInst>(&inst))
  {
    emitBranch(*branch_inst);
  }
  else if (const auto *ret_inst = std::get_if<ir::ReturnInst>(&inst))
  {
    emitReturn(*ret_inst);
  }
  else if (const auto *phi_inst = std::get_if<ir::PhiInst>(&inst))
  {
    (void)phi_inst;
  }
}

void CodeGenerator::emitAlloca(const ir::AllocaInst &inst)
{
  const int data_offset =
      frame_.alloca_data_offsets_.at(inst.return_ptr_.value_id_);
  const int ptr_offset = frame_.value_offsets_.at(inst.return_ptr_.value_id_);
  emitAddrFromS0("t0", data_offset);
  emitStoreToS0("t0", ptr_offset, 4);
}

void CodeGenerator::emitLoad(const ir::LoadInst &inst)
{
  ir::TypeLayout layout = module_->getTypeLayout(inst.type_id_);
  if (layout.size_ == 0)
  {
    return;
  }
  const int ptr_offset = frame_.value_offsets_.at(inst.ptr_.value_id_);
  const int dst_offset = frame_.value_offsets_.at(inst.return_value_.value_id_);
  if (isCompoundType(inst.type_id_, *module_))
  {
    emitLoadFromS0("t4", ptr_offset, 4);
    emitAddrFromS0("t3", dst_offset);
    emitMemCopy("t3", "t4", layout.size_, layout.align_);
    return;
  }
  emitLoadFromS0("t0", ptr_offset, 4);
  emitLoadOffset("t1", "t0", 0, layout.size_);
  emitStoreToS0("t1", dst_offset, layout.size_);
}

void CodeGenerator::emitStore(const ir::StoreInst &inst)
{
  ir::TypeLayout layout = module_->getTypeLayout(inst.type_id_);
  if (layout.size_ == 0)
  {
    return;
  }
  const int ptr_offset = frame_.value_offsets_.at(inst.ptr_.value_id_);
  if (isCompoundType(inst.type_id_, *module_))
  {
    const ir::Value &val = std::get<ir::Value>(inst.operand_);
    const int src_offset = frame_.value_offsets_.at(val.value_id_);
    emitAddrFromS0("t4", src_offset);
    emitLoadFromS0("t3", ptr_offset, 4);
    emitMemCopy("t3", "t4", layout.size_, layout.align_);
    return;
  }
  emitLoadScalarOperand(inst.operand_, "t0");
  emitLoadFromS0("t1", ptr_offset, 4);
  emitStoreOffset("t0", "t1", 0, layout.size_);
}

void CodeGenerator::emitBinary(const ir::BinaryInst &inst)
{
  emitLoadScalarOperand(inst.lhs_operand_, "t0");
  emitLoadScalarOperand(inst.rhs_operand_, "t1");
  switch (inst.op_)
  {
  case ir::BinaryOp::Add:
    emitter_->emitAdd("t0", "t0", "t1");
    break;
  case ir::BinaryOp::Sub:
    emitter_->emitSub("t0", "t0", "t1");
    break;
  case ir::BinaryOp::Mul:
    emitter_->emitMul("t0", "t0", "t1");
    break;
  case ir::BinaryOp::SignedDiv:
    emitter_->emitDiv("t0", "t0", "t1");
    break;
  case ir::BinaryOp::UnsignedDiv:
    emitter_->emitDivu("t0", "t0", "t1");
    break;
  case ir::BinaryOp::SignedRem:
    emitter_->emitRem("t0", "t0", "t1");
    break;
  case ir::BinaryOp::UnsignedRem:
    emitter_->emitRemu("t0", "t0", "t1");
    break;
  case ir::BinaryOp::BitAnd:
    emitter_->emitAnd("t0", "t0", "t1");
    break;
  case ir::BinaryOp::BitOr:
    emitter_->emitOr("t0", "t0", "t1");
    break;
  case ir::BinaryOp::BitXor:
    emitter_->emitXor("t0", "t0", "t1");
    break;
  case ir::BinaryOp::ShiftLeft:
    emitter_->emitSll("t0", "t0", "t1");
    break;
  case ir::BinaryOp::LogicalShiftRight:
    emitter_->emitSrl("t0", "t0", "t1");
    break;
  case ir::BinaryOp::ArithmeticShiftRight:
    emitter_->emitSra("t0", "t0", "t1");
    break;
  }
  const int dst_offset = frame_.value_offsets_.at(inst.return_value_.value_id_);
  const std::size_t size = module_->getTypeLayout(inst.type_id_).size_;
  emitStoreToS0("t0", dst_offset, size);
}

void CodeGenerator::emitCompare(const ir::CompareInst &inst)
{
  emitLoadScalarOperand(inst.lhs_operand_, "t0");
  emitLoadScalarOperand(inst.rhs_operand_, "t1");
  switch (inst.op_)
  {
  case ir::CompareOp::Equal:
    emitter_->emitSub("t0", "t0", "t1");
    emitter_->emitSeqz("t0", "t0");
    break;
  case ir::CompareOp::NotEqual:
    emitter_->emitSub("t0", "t0", "t1");
    emitter_->emitSnez("t0", "t0");
    break;
  case ir::CompareOp::SignedLess:
    emitter_->emitSlt("t0", "t0", "t1");
    break;
  case ir::CompareOp::SignedLessEqual:
    emitter_->emitSlt("t0", "t1", "t0");
    emitter_->emitXori("t0", "t0", 1);
    break;
  case ir::CompareOp::SignedGreater:
    emitter_->emitSlt("t0", "t1", "t0");
    break;
  case ir::CompareOp::SignedGreaterEqual:
    emitter_->emitSlt("t0", "t0", "t1");
    emitter_->emitXori("t0", "t0", 1);
    break;
  case ir::CompareOp::UnsignedLess:
    emitter_->emitSltu("t0", "t0", "t1");
    break;
  case ir::CompareOp::UnsignedLessEqual:
    emitter_->emitSltu("t0", "t1", "t0");
    emitter_->emitXori("t0", "t0", 1);
    break;
  case ir::CompareOp::UnsignedGreater:
    emitter_->emitSltu("t0", "t1", "t0");
    break;
  case ir::CompareOp::UnsignedGreaterEqual:
    emitter_->emitSltu("t0", "t0", "t1");
    emitter_->emitXori("t0", "t0", 1);
    break;
  }
  const int dst_offset = frame_.value_offsets_.at(inst.return_value_.value_id_);
  emitStoreToS0("t0", dst_offset, 1);
}

void CodeGenerator::emitCast(const ir::CastInst &inst)
{
  emitLoadScalarOperand(inst.from_operand_, "t0");
  switch (inst.op_)
  {
  case ir::CastOp::Trunc:
  {
    ir::IRType to_type = module_->ir_type_table_.getType(inst.to_type_id_);
    if (const auto *int_type = std::get_if<ir::IntegerIRType>(&to_type))
    {
      if (int_type->bit_width_ == 1)
      {
        emitter_->emitAndi("t0", "t0", 1);
      }
    }
    break;
  }
  case ir::CastOp::ZeroExt:
    // lbu 与 i1 常量已零扩展，无需额外指令
    break;
  case ir::CastOp::SignExt:
  {
    ir::IRType from_type = module_->ir_type_table_.getType(inst.from_type_id_);
    if (const auto *int_type = std::get_if<ir::IntegerIRType>(&from_type))
    {
      if (int_type->bit_width_ == 1)
      {
        emitter_->emitNeg("t0", "t0");
      }
    }
    break;
  }
  }
  const int dst_offset = frame_.value_offsets_.at(inst.return_value_.value_id_);
  const std::size_t dst_size = module_->getTypeLayout(inst.to_type_id_).size_;
  emitStoreToS0("t0", dst_offset, dst_size);
}

void CodeGenerator::emitGetElementPtr(const ir::GetElementPtrInst &inst)
{
  const int ptr_offset = frame_.value_offsets_.at(inst.ptr_.value_id_);
  emitLoadFromS0("t0", ptr_offset, 4);
  ir::IRTypeId cur_type_id = inst.type_id_;
  // 计算目标地址
  for (std::size_t i = 0; i < inst.indexs_.size(); i++)
  {
    const ir::Operand &index_op = inst.indexs_[i];
    if (i == 0)
    {
      // 第 0 维按整体大小偏移
      const std::size_t step = module_->getTypeLayout(cur_type_id).size_;
      if (step == 0)
      {
        continue;
      }
      if (const auto *imm = std::get_if<ir::IntegerConst>(&index_op))
      {
        const int offset = static_cast<int>(imm->value_ * step);
        emitAddImm("t0", "t0", offset);
      }
      else
      {
        emitLoadScalarOperand(index_op, "t1");
        if (step != 1)
        {
          emitter_->emitLi("t2", static_cast<std::int32_t>(step));
          emitter_->emitMul("t1", "t1", "t2");
        }
        emitter_->emitAdd("t0", "t0", "t1");
      }
      continue;
    }
    // 其余维要缩小type
    ir::IRType cur_type = module_->ir_type_table_.getType(cur_type_id);
    if (const auto *struct_type = std::get_if<ir::StructIRType>(&cur_type))
    {
      const std::size_t field_idx =
          static_cast<std::size_t>(std::get<ir::IntegerConst>(index_op).value_);
      const int offset = static_cast<int>(
          module_->getTypeLayout(cur_type_id).field_offsets_.at(field_idx));
      emitAddImm("t0", "t0", offset);
      cur_type_id =
          module_->structs_.at(struct_type->struct_id_).types_.at(field_idx);
    }
    else if (const auto *array_type = std::get_if<ir::ArrayIRType>(&cur_type))
    {
      const ir::IRTypeId elem_type_id = array_type->element_type_id_;
      const std::size_t step = module_->getTypeLayout(elem_type_id).size_;
      if (step > 0)
      {
        if (const auto *imm = std::get_if<ir::IntegerConst>(&index_op))
        {
          const int offset = static_cast<int>(imm->value_ * step);
          emitAddImm("t0", "t0", offset);
        }
        else
        {
          emitLoadScalarOperand(index_op, "t1");
          if (step != 1)
          {
            emitter_->emitLi("t2", static_cast<std::int32_t>(step));
            emitter_->emitMul("t1", "t1", "t2");
          }
          emitter_->emitAdd("t0", "t0", "t1");
        }
      }
      cur_type_id = elem_type_id;
    }
  }
  // 地址load到value栈槽里
  const int dst_offset = frame_.value_offsets_.at(inst.return_ptr_.value_id_);
  emitStoreToS0("t0", dst_offset, 4);
}

void CodeGenerator::emitJump(const ir::JumpInst &inst)
{
  emitter_->emitJ(getBlockLabel(current_func_id_, inst.target_block_id_));
}

void CodeGenerator::emitBranch(const ir::BranchInst &inst)
{
  emitLoadScalarOperand(inst.cond_operand_, "t0");
  const std::string false_jump_label = nextLabel("br"); // 小跳
  emitter_->emitBeqz("t0", false_jump_label);
  emitter_->emitJ(getBlockLabel(current_func_id_, inst.true_block_id_));
  emitter_->emitLabel(false_jump_label);
  emitter_->emitJ(getBlockLabel(current_func_id_, inst.false_block_id_));
}

void CodeGenerator::emitReturn(const ir::ReturnInst &inst)
{
  if (inst.return_operand_.has_value())
  {
    const ir::Operand &ret_op = inst.return_operand_.value();
    const ir::IRTypeId ret_type_id = ir::getOperandTypeId(ret_op);
    ir::TypeLayout layout = module_->getTypeLayout(ret_type_id);
    if (layout.size_ > 0)
    {
      if (isCompoundType(ret_type_id, *module_))
      {
        const ir::Value &ret_val = std::get<ir::Value>(ret_op);
        const int src_offset = frame_.value_offsets_.at(ret_val.value_id_);
        emitAddrFromS0("t4", src_offset);
        emitLoadFromS0("t3", frame_.sret_ptr_offset_.value(), 4);
        emitMemCopy("t3", "t4", layout.size_, layout.align_);
      }
      else
      {
        emitLoadScalarOperand(ret_op, "a0");
      }
    }
  }
  emitter_->emitJ(getEpilogueLabel(current_func_id_));
}

void CodeGenerator::emitCall(const ir::CallInst &inst)
{
  ir::TypeLayout ret_layout = module_->getTypeLayout(inst.return_type_id_);
  const bool has_sret =
      isCompoundType(inst.return_type_id_, *module_) && ret_layout.size_ > 0;
  std::size_t machine_arg_idx = 0;
  // 需要接收非空复合体
  if (has_sret)
  {
    const int sret_dst_offset =
        inst.return_value_.has_value()
            ? frame_.value_offsets_.at(inst.return_value_.value().value_id_)
            : frame_.discard_sret_offset_;
    emitAddrFromS0("a0", sret_dst_offset);
    machine_arg_idx = 1;
  }
  // 传参
  for (const ir::Operand &arg : inst.arg_operands_)
  {
    // 准备参数
    const ir::IRTypeId arg_type_id = ir::getOperandTypeId(arg);
    ir::TypeLayout arg_layout = module_->getTypeLayout(arg_type_id);
    if (arg_layout.size_ == 0)
    {
      continue;
    }
    if (isCompoundType(arg_type_id, *module_))
    {
      const ir::Value &arg_val = std::get<ir::Value>(arg);
      emitAddrFromS0("t0", frame_.value_offsets_.at(arg_val.value_id_));
    }
    else
    {
      emitLoadScalarOperand(arg, "t0");
    }
    // 传递参数
    if (machine_arg_idx < 8)
    {
      emitter_->emitMv("a" + std::to_string(machine_arg_idx), "t0");
    }
    else
    {
      const int arg_offset = static_cast<int>((machine_arg_idx - 8) * 4);
      emitStoreOffset("t0", "sp", arg_offset, 4);
    }
    machine_arg_idx++;
  }
  // 函数调用
  emitter_->emitCall(getFunctionSymbol(inst.func_id_));
  // 接收返回值
  if (inst.return_value_.has_value() && ret_layout.size_ > 0 && !has_sret)
  {
    const int ret_offset =
        frame_.value_offsets_.at(inst.return_value_.value().value_id_);
    emitStoreToS0("a0", ret_offset, ret_layout.size_);
  }
}

bool CodeGenerator::isImm12(int imm) const
{
  return imm >= -2048 && imm <= 2047;
}

std::string CodeGenerator::nextLabel(const char *prefix)
{
  std::string label = ".L";
  label += prefix;
  label += '_';
  label += std::to_string(label_counter_);
  label_counter_++;
  return label;
}

std::string CodeGenerator::getFunctionSymbol(FunctionId func_id) const
{
  auto it = module_->selected_function_id_to_names_.find(func_id);
  if (it != module_->selected_function_id_to_names_.end())
  {
    return it->second;
  }
  return "f" + std::to_string(func_id);
}

std::string CodeGenerator::getBlockLabel(FunctionId func_id,
                                         ir::BlockId block_id) const
{
  return ".L" + getFunctionSymbol(func_id) + "_bb" + std::to_string(block_id);
}

std::string CodeGenerator::getEpilogueLabel(FunctionId func_id) const
{
  return ".L" + getFunctionSymbol(func_id) + "_epilogue";
}

void CodeGenerator::emitAddImm(const std::string &rd, const std::string &rs,
                               int imm)
{
  if (imm == 0)
  {
    if (rd != rs)
    {
      emitter_->emitMv(rd, rs);
    }
    return;
  }
  if (isImm12(imm))
  {
    emitter_->emitAddi(rd, rs, imm);
    return;
  }
  // 大立即数，需要用t6过渡一下
  emitter_->emitLi("t6", imm);
  emitter_->emitAdd(rd, rs, "t6");
}

void CodeGenerator::emitLoadOffset(const std::string &rd,
                                   const std::string &base, int offset,
                                   std::size_t size)
{
  if (isImm12(offset))
  {
    if (size == 1)
    {
      emitter_->emitLbu(rd, offset, base);
    }
    else if (size == 4)
    {
      emitter_->emitLw(rd, offset, base);
    }
    else
    {
      throw std::runtime_error("Unsupported scalar load size");
    }
    return;
  }
  // 超 12 位偏移借 t6 算地址
  emitter_->emitLi("t6", offset);
  emitter_->emitAdd("t6", base, "t6");
  if (size == 1)
  {
    emitter_->emitLbu(rd, 0, "t6");
  }
  else if (size == 4)
  {
    emitter_->emitLw(rd, 0, "t6");
  }
  else
  {
    throw std::runtime_error("Unsupported scalar load size");
  }
}

void CodeGenerator::emitStoreOffset(const std::string &rs,
                                    const std::string &base, int offset,
                                    std::size_t size)
{
  if (isImm12(offset))
  {
    if (size == 1)
    {
      emitter_->emitSb(rs, offset, base);
    }
    else if (size == 4)
    {
      emitter_->emitSw(rs, offset, base);
    }
    else
    {
      throw std::runtime_error("Unsupported scalar store size");
    }
    return;
  }
  // 超12位借用t6算地址
  emitter_->emitLi("t6", offset);
  emitter_->emitAdd("t6", base, "t6");
  if (size == 1)
  {
    emitter_->emitSb(rs, 0, "t6");
  }
  else if (size == 4)
  {
    emitter_->emitSw(rs, 0, "t6");
  }
  else
  {
    throw std::runtime_error("Unsupported scalar store size");
  }
}

void CodeGenerator::emitLoadFromS0(const std::string &rd, int offset,
                                   std::size_t size)
{
  emitLoadOffset(rd, "s0", offset, size);
}

void CodeGenerator::emitStoreToS0(const std::string &rs, int offset,
                                  std::size_t size)
{
  emitStoreOffset(rs, "s0", offset, size);
}

void CodeGenerator::emitAddrFromS0(const std::string &rd, int offset)
{
  emitAddImm(rd, "s0", offset);
}

void CodeGenerator::emitMemCopy(const std::string &dst_reg,
                                const std::string &src_reg, std::size_t size,
                                std::size_t align)
{
  if (size == 0)
  {
    return;
  }
  // 让dst_reg = t3, src_reg = t4
  if (dst_reg == "t4" && src_reg == "t3")
  {
    emitter_->emitMv("t6", "t3");
    emitter_->emitMv("t3", "t4");
    emitter_->emitMv("t4", "t6");
  }
  else if (src_reg == "t3")
  {
    emitter_->emitMv("t4", "t3");
    if (dst_reg != "t3")
    {
      emitter_->emitMv("t3", dst_reg);
    }
  }
  else
  {
    if (dst_reg != "t3")
    {
      emitter_->emitMv("t3", dst_reg);
    }
    if (src_reg != "t4")
    {
      emitter_->emitMv("t4", src_reg);
    }
  }

  const bool word_copy = (align >= 4) && (size % 4 == 0);
  const int step = word_copy ? 4 : 1;
  const std::string loop_label = nextLabel("copy");
  // 循环拷贝 t4 -> t3
  emitter_->emitLi("t5", static_cast<std::int32_t>(size));
  emitter_->emitLabel(loop_label);
  if (word_copy)
  {
    emitter_->emitLw("t6", 0, "t4"); // 内容load到t6
    emitter_->emitSw("t6", 0, "t3"); // 再写入t3地址
  }
  else
  {
    emitter_->emitLbu("t6", 0, "t4"); // 内容load到t6
    emitter_->emitSb("t6", 0, "t3"); // 再写入t3地址
  }
  // 更新地址和剩余size
  emitter_->emitAddi("t4", "t4", step);
  emitter_->emitAddi("t3", "t3", step);
  emitter_->emitAddi("t5", "t5", -step);
  emitter_->emitBnez("t5", loop_label);
}

void CodeGenerator::emitLoadScalarOperand(const ir::Operand &operand,
                                          const std::string &rd)
{
  if (const auto *val = std::get_if<ir::Value>(&operand)) // 普通value则查栈偏移和size，然后load出来
  {
    const int offset = frame_.value_offsets_.at(val->value_id_);
    const std::size_t size = module_->getTypeLayout(val->type_id_).size_;
    emitLoadFromS0(rd, offset, size);
    return;
  }
  if (const auto *imm = std::get_if<ir::IntegerConst>(&operand)) // 整数常量要么i1要么i32
  {
    ir::IRType type = module_->ir_type_table_.getType(imm->type_id_);
    if (const auto *int_type = std::get_if<ir::IntegerIRType>(&type))
    {
      if (int_type->bit_width_ == 1)
      {
        emitter_->emitLi(rd, static_cast<std::int32_t>(imm->value_ & 1ULL));
        return;
      }
    }
    emitter_->emitLi(
        rd, static_cast<std::int32_t>(static_cast<std::uint32_t>(imm->value_)));
    return;
  }
  // 空指针
  emitter_->emitLi(rd, 0);
}

} // namespace codegen
