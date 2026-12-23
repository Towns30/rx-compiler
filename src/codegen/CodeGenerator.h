#pragma once

#include "../ir/IRSymbol.h"
#include "AsmEmitter.h"
#include "FrameLayout.h"
#include <cstddef>
#include <ostream>
#include <string>

namespace codegen
{

class CodeGenerator
{
public:
  void generateAsm(ir::Module &module, std::ostream &output);

private:
  void emitFunction(const ir::Function &function);
  void emitInstruction(const ir::Instruction &inst);
  void emitAlloca(const ir::AllocaInst &inst);
  void emitLoad(const ir::LoadInst &inst);
  void emitStore(const ir::StoreInst &inst);
  void emitBinary(const ir::BinaryInst &inst);
  void emitCompare(const ir::CompareInst &inst);
  void emitCast(const ir::CastInst &inst);
  void emitGetElementPtr(const ir::GetElementPtrInst &inst);
  void emitJump(const ir::JumpInst &inst);
  void emitBranch(const ir::BranchInst &inst);
  void emitReturn(const ir::ReturnInst &inst);
  void emitCall(const ir::CallInst &inst);

  bool isImm12(int imm) const; // 是否是12位立即数
  std::string nextLabel(const char *prefix);
  std::string getFunctionSymbol(FunctionId func_id) const; // 生成函数label
  std::string getBlockLabel(FunctionId func_id, ir::BlockId block_id) const; // 生成函数内部的块label
  std::string getEpilogueLabel(FunctionId func_id) const; // 生成函数尾部代码块的label

  void emitAddImm(const std::string &rd, const std::string &rs, int imm);// add rd rs imm
  void emitLoadOffset(const std::string &rd, const std::string &base,
                      int offset, std::size_t size);
  void emitStoreOffset(const std::string &rs, const std::string &base,
                       int offset, std::size_t size);
  void emitLoadFromS0(const std::string &rd, int offset, std::size_t size);
  void emitStoreToS0(const std::string &rs, int offset, std::size_t size);
  void emitAddrFromS0(const std::string &rd, int offset);
  void emitMemCopy(const std::string &dst_reg, const std::string &src_reg,
                   std::size_t size, std::size_t align); // 将src_reg中指向的地址开始的size字节拷贝到dst_reg中指向的地址，align >= 4则4字节拷贝，否则1字节拷贝
  void emitLoadScalarOperand(const ir::Operand &operand, const std::string &rd); // 将操作数装入寄存器，不能处理复合体，只处理普通i32, i1, ptr, 整数常量和空指针

  AsmEmitter *emitter_ = nullptr;
  ir::Module *module_ = nullptr;
  FrameLayout frame_; // 当前正在翻译的函数栈信息
  FunctionId current_func_id_ = 0;
  std::size_t label_counter_ = 0;
};

} // namespace codegen
