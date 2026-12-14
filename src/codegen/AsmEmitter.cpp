#include "AsmEmitter.h"

namespace codegen
{

AsmEmitter::AsmEmitter(std::ostream &output) : output_(output) {}

void AsmEmitter::emitRType(const char *op, const std::string &rd,
                           const std::string &rs1, const std::string &rs2)
{
  output_ << "  " << op << ' ' << rd << ", " << rs1 << ", " << rs2 << '\n';
}

void AsmEmitter::emitIType(const char *op, const std::string &rd,
                           const std::string &rs1, int imm)
{
  output_ << "  " << op << ' ' << rd << ", " << rs1 << ", " << imm << '\n';
}

void AsmEmitter::emitUnary(const char *op, const std::string &rd,
                           const std::string &rs)
{
  output_ << "  " << op << ' ' << rd << ", " << rs << '\n';
}

void AsmEmitter::emitMem(const char *op, const std::string &reg, int offset,
                         const std::string &base)
{
  output_ << "  " << op << ' ' << reg << ", " << offset << '(' << base << ")\n";
}

void AsmEmitter::emitDirective(const std::string &directive)
{
  output_ << "  " << directive << '\n';
}

void AsmEmitter::emitLabel(const std::string &label)
{
  output_ << label << ":\n";
}

void AsmEmitter::emitLi(const std::string &rd, std::int32_t imm)
{
  output_ << "  li " << rd << ", " << imm << '\n';
}

void AsmEmitter::emitMv(const std::string &rd, const std::string &rs)
{
  emitUnary("mv", rd, rs);
}

void AsmEmitter::emitLw(const std::string &rd, int offset,
                        const std::string &base)
{
  emitMem("lw", rd, offset, base);
}

void AsmEmitter::emitSw(const std::string &rs, int offset,
                        const std::string &base)
{
  emitMem("sw", rs, offset, base);
}

void AsmEmitter::emitLbu(const std::string &rd, int offset,
                         const std::string &base)
{
  emitMem("lbu", rd, offset, base);
}

void AsmEmitter::emitSb(const std::string &rs, int offset,
                        const std::string &base)
{
  emitMem("sb", rs, offset, base);
}

void AsmEmitter::emitAdd(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("add", rd, rs1, rs2);
}

void AsmEmitter::emitSub(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("sub", rd, rs1, rs2);
}

void AsmEmitter::emitAddi(const std::string &rd, const std::string &rs1,
                          int imm)
{
  emitIType("addi", rd, rs1, imm);
}

void AsmEmitter::emitNeg(const std::string &rd, const std::string &rs)
{
  emitUnary("neg", rd, rs);
}

void AsmEmitter::emitMul(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("mul", rd, rs1, rs2);
}

void AsmEmitter::emitDiv(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("div", rd, rs1, rs2);
}

void AsmEmitter::emitDivu(const std::string &rd, const std::string &rs1,
                          const std::string &rs2)
{
  emitRType("divu", rd, rs1, rs2);
}

void AsmEmitter::emitRem(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("rem", rd, rs1, rs2);
}

void AsmEmitter::emitRemu(const std::string &rd, const std::string &rs1,
                          const std::string &rs2)
{
  emitRType("remu", rd, rs1, rs2);
}

void AsmEmitter::emitAnd(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("and", rd, rs1, rs2);
}

void AsmEmitter::emitOr(const std::string &rd, const std::string &rs1,
                        const std::string &rs2)
{
  emitRType("or", rd, rs1, rs2);
}

void AsmEmitter::emitXor(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("xor", rd, rs1, rs2);
}

void AsmEmitter::emitAndi(const std::string &rd, const std::string &rs1,
                          int imm)
{
  emitIType("andi", rd, rs1, imm);
}

void AsmEmitter::emitXori(const std::string &rd, const std::string &rs1,
                          int imm)
{
  emitIType("xori", rd, rs1, imm);
}

void AsmEmitter::emitSll(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("sll", rd, rs1, rs2);
}

void AsmEmitter::emitSrl(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("srl", rd, rs1, rs2);
}

void AsmEmitter::emitSra(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("sra", rd, rs1, rs2);
}

void AsmEmitter::emitSlt(const std::string &rd, const std::string &rs1,
                         const std::string &rs2)
{
  emitRType("slt", rd, rs1, rs2);
}

void AsmEmitter::emitSltu(const std::string &rd, const std::string &rs1,
                          const std::string &rs2)
{
  emitRType("sltu", rd, rs1, rs2);
}

void AsmEmitter::emitSeqz(const std::string &rd, const std::string &rs)
{
  emitUnary("seqz", rd, rs);
}

void AsmEmitter::emitSnez(const std::string &rd, const std::string &rs)
{
  emitUnary("snez", rd, rs);
}

void AsmEmitter::emitJ(const std::string &label)
{
  output_ << "  j " << label << '\n';
}

void AsmEmitter::emitBeqz(const std::string &rs, const std::string &label)
{
  output_ << "  beqz " << rs << ", " << label << '\n';
}

void AsmEmitter::emitBnez(const std::string &rs, const std::string &label)
{
  output_ << "  bnez " << rs << ", " << label << '\n';
}

void AsmEmitter::emitCall(const std::string &symbol)
{
  output_ << "  call " << symbol << '\n';
}

void AsmEmitter::emitRet()
{
  output_ << "  ret\n";
}

} // namespace codegen
