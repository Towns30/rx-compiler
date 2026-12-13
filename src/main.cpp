#include <antlr4-runtime.h>

#include <fstream>
#include <iostream>
#include <string>

#include "RxLexer.h"
#include "RxParser.h"
#include "codegen/CodeGenerator.h"
#include "frontend/AstBuilder.h"
#include "ir/IRGenerator.h"
#include "semantic/SemanticAnalyzer.h"
#include "ir/IRPrinter.h"

void printTree(antlr4::tree::ParseTree *node, const rx::RxParser &parser,
               int depth = 0)
{
  std::cout << std::string(depth * 2, ' ');
  if (auto *terminal = dynamic_cast<antlr4::tree::TerminalNode *>(node))
  {
    std::cout << "'" << terminal->getText() << "'\n";
    return;
  }
  if (auto *rule = dynamic_cast<antlr4::ParserRuleContext *>(node))
  {
    std::size_t index = rule->getRuleIndex();
    std::cout << parser.getRuleNames().at(index) << '\n';
  }
  else
  {
    std::cout << node->getText() << '\n';
  }

  for (auto *child : node->children)
  {
    printTree(child, parser, depth + 1);
  }
}

int main(int argc, char *argv[])
{
  enum class EmitMode
  {
    None,
    IR,
    Asm
  };

  EmitMode mode = EmitMode::None;
  std::string source_path;
  std::string output_path;

  if (argc == 2)
  {
    mode = EmitMode::None;
    source_path = argv[1];
  }
  else if (argc == 3)
  {
    source_path = argv[1];
    output_path = argv[2];
    mode = output_path.ends_with(".s") ? EmitMode::Asm : EmitMode::IR;
  }
  else if (argc == 4)
  {
    std::string flag = argv[1];
    if (flag == "--emit-ir")
    {
      mode = EmitMode::IR;
    }
    else if (flag == "--emit-asm")
    {
      mode = EmitMode::Asm;
    }
    else
    {
      std::cerr << "Usage: " << argv[0]
                << " [--emit-ir|--emit-asm] <source> [output]\n";
      return 2;
    }
    source_path = argv[2];
    output_path = argv[3];
  }
  else
  {
    std::cerr << "Usage: " << argv[0]
              << " [--emit-ir|--emit-asm] <source> [output]\n";
    return 2;
  }

  std::ifstream source(source_path);
  if (!source)
  {
    std::cerr << "Cannot open file: " << source_path << '\n';
    return 2;
  }
  antlr4::ANTLRInputStream input(source);
  rx::RxLexer lexer(&input);
  antlr4::CommonTokenStream tokens(&lexer);
  rx::RxParser parser(&tokens);
  auto *tree = parser.crate();
  if (lexer.getNumberOfSyntaxErrors() != 0 ||
      parser.getNumberOfSyntaxErrors() != 0)
  {
    return 1;
  }
  AstBuilder ast_builder;
  // printTree(tree, parser);
  auto ast_tree = ast_builder.Build(tree);
  semantic::SemanticAnalyzer semantic_analyzer;
  semantic::SemanticContext semantic_context;
  if (!semantic_analyzer.SemanticCheck(*(ast_tree.get()), semantic_context))
  {
    return 1;
  }
  if (mode == EmitMode::None)
  {
    return 0;
  }
  ir::IRGenerator ir_generator(ast_tree.get());
  ir::Module module = ir_generator.generateIR(semantic_context);
  std::ofstream output(output_path);
  if (!output)
  {
    std::cerr << "Cannot open output file: " << output_path << '\n';
    return 2;
  }
  if (mode == EmitMode::IR)
  {
    ir::IRPrinter ir_printer(module.ir_type_table_, output);
    ir_printer.printIR(module);
  }
  else
  {
    codegen::CodeGenerator code_generator;
    code_generator.generateAsm(module, output);
  }
  return 0;
}