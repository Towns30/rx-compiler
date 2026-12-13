#pragma once

#include "../ir/IRSymbol.h"
#include <ostream>

namespace codegen
{

class CodeGenerator
{
public:
  void generateAsm(ir::Module &module, std::ostream &output);
};

} // namespace codegen
