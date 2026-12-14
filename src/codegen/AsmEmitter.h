#pragma once

#include <cstdint>
#include <ostream>
#include <string>

namespace codegen
{

class AsmEmitter
{
public:
  explicit AsmEmitter(std::ostream &output);

  void emitDirective(const std::string &directive);
  void emitLabel(const std::string &label);

  void emitLi(const std::string &rd, std::int32_t imm);
  void emitMv(const std::string &rd, const std::string &rs);

  void emitLw(const std::string &rd, int offset, const std::string &base);
  void emitSw(const std::string &rs, int offset, const std::string &base);
  void emitLbu(const std::string &rd, int offset, const std::string &base);
  void emitSb(const std::string &rs, int offset, const std::string &base);

  void emitAdd(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitSub(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitAddi(const std::string &rd, const std::string &rs1, int imm);
  void emitNeg(const std::string &rd, const std::string &rs);
  void emitMul(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitDiv(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitDivu(const std::string &rd, const std::string &rs1,
                const std::string &rs2);
  void emitRem(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitRemu(const std::string &rd, const std::string &rs1,
                const std::string &rs2);

  void emitAnd(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitOr(const std::string &rd, const std::string &rs1,
              const std::string &rs2);
  void emitXor(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitAndi(const std::string &rd, const std::string &rs1, int imm);
  void emitXori(const std::string &rd, const std::string &rs1, int imm);
  void emitSll(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitSrl(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitSra(const std::string &rd, const std::string &rs1,
               const std::string &rs2);

  void emitSlt(const std::string &rd, const std::string &rs1,
               const std::string &rs2);
  void emitSltu(const std::string &rd, const std::string &rs1,
                const std::string &rs2);
  void emitSeqz(const std::string &rd, const std::string &rs);
  void emitSnez(const std::string &rd, const std::string &rs);

  void emitJ(const std::string &label);
  void emitBeqz(const std::string &rs, const std::string &label);
  void emitBnez(const std::string &rs, const std::string &label);
  void emitCall(const std::string &symbol);
  void emitRet();

private:
  void emitRType(const char *op, const std::string &rd, const std::string &rs1,
                 const std::string &rs2);
  void emitIType(const char *op, const std::string &rd, const std::string &rs1,
                 int imm);
  void emitUnary(const char *op, const std::string &rd, const std::string &rs);
  void emitMem(const char *op, const std::string &reg, int offset,
               const std::string &base);

  std::ostream &output_;
};

} // namespace codegen
