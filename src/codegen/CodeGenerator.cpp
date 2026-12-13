#include "CodeGenerator.h"

namespace codegen
{

void CodeGenerator::generateAsm(ir::Module &module, std::ostream &output)
{
  (void)module;
  output << ".text\n";
}

} // namespace codegen
