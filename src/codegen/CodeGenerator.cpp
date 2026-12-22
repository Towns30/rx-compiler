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
  (void)function;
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
