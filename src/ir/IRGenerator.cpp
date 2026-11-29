#include "IRGenerator.h"
#include <cassert>
#include <stdexcept>
#include <utility>

namespace ir
{

Module IRGenerator::generateIR(semantic::SemanticContext &semantic_ctx)
{
  // 先登记所有结构体类型
  next_internal_struct_id_ = semantic_ctx.structs_.size();
  registerStruct(semantic_ctx);
  fillStructField(semantic_ctx);
  fillFunctionDef(semantic_ctx);
  registerExternalFunctions(semantic_ctx);
  generateFunctionBody(semantic_ctx);
  generateEntryMain(semantic_ctx);
  return module_;
}

void IRGenerator::generateEntryMain(semantic::SemanticContext &semantic_ctx)
{
  // 添加自建main函数
  FunctionId source_main_id =
      semantic_ctx.func_const_name_to_symbol_.at("main").index_;
  IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  FunctionId entry_main_id = next_runtime_func_id;
  next_runtime_func_id++;
  Function entry_main{.func_id_ = entry_main_id,
                      .return_type_id_ = int32_type_id,
                      .arg_values_ = {}};
  // main名字需要被打印
  module_.functions_.emplace(entry_main_id, entry_main);
  module_.selected_function_id_to_names_.emplace(entry_main_id, "main");
  module_.selected_function_name_to_function_id_.emplace("main", entry_main_id);
  // 调用原main函数并返回0
  current_function_id_ = entry_main_id;
  BlockId entry_block_id = newBlock();
  setInsertPoint(entry_block_id);
  emitCall(source_main_id, {});
  emitReturn(IntegerConst{.value_ = 0, .type_id_ = int32_type_id});
}

IRTypeId IRGenerator::lowerType(semantic::TypeId semantic_type_id,
                                semantic::SemanticContext &semantic_ctx)
{
  auto it = semantic_type_id_to_ir_type_id_.find(semantic_type_id);
  if (it != semantic_type_id_to_ir_type_id_.end()) // 若有直接返回
  {
    return it->second;
  }
  const semantic::SemType &semantic_type =
      semantic_ctx.getType(semantic_type_id);
  IRTypeId ir_type_id;
  if (dynamic_cast<const semantic::IntegerSemType *>(&semantic_type))
  {
    ir_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  }
  else if (dynamic_cast<const semantic::BoolSemType *>(&semantic_type))
  {
    ir_type_id = module_.ir_type_table_.getOrCreateIntegerType(1);
  }
  else if (dynamic_cast<const semantic::UnitSemType *>(&semantic_type))
  {
    ir_type_id = module_.ir_type_table_.getOrCreateVoidType();
  }
  else if (dynamic_cast<const semantic::ReferenceSemType *>(&semantic_type))
  {
    ir_type_id = module_.ir_type_table_.getOrCreatePointerType();
  }
  else if (dynamic_cast<const semantic::BoxSemType *>(&semantic_type))
  {
    ir_type_id = module_.ir_type_table_.getOrCreatePointerType();
  }
  else if (const auto *array_type =
               dynamic_cast<const semantic::ArraySemType *>(&semantic_type))
  {
    IRTypeId element_type_id =
        lowerType(array_type->element_type_id_, semantic_ctx);
    ir_type_id = module_.ir_type_table_.getOrCreateArrayType(
        element_type_id, static_cast<std::size_t>(array_type->length_));
  }
  else if (dynamic_cast<const semantic::VecSemType *>(&semantic_type))
  {
    auto ptr_type_id = module_.ir_type_table_.getOrCreatePointerType();
    auto int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    StructId struct_id = next_internal_struct_id_;
    next_internal_struct_id_++;
    Struct vec_struct;
    vec_struct.struct_id_ = struct_id;
    vec_struct.types_ = {ptr_type_id, int32_type_id, int32_type_id};
    module_.structs_.emplace(struct_id, vec_struct);
    ir_type_id = module_.ir_type_table_.createStructType(struct_id);
  }
  semantic_type_id_to_ir_type_id_.emplace(semantic_type_id, ir_type_id);
  return ir_type_id;
}

void IRGenerator::registerExternalFunctions(
    semantic::SemanticContext &semantic_ctx)
{
  next_runtime_func_id = semantic_ctx.functions_.size();
  IRTypeId ptr_type_id = module_.ir_type_table_.getOrCreatePointerType();
  IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  // vec_push
  Function rx_vec_push{
      .func_id_ = next_runtime_func_id,
      .return_type_id_ = module_.ir_type_table_.getOrCreateVoidType(),
      .arg_values_ = {newValue(ptr_type_id), newValue(ptr_type_id),
                      newValue(int32_type_id), newValue(int32_type_id),
                      newValue(int32_type_id)}};
  next_runtime_func_id++;
  module_.functions_.emplace(rx_vec_push.func_id_, rx_vec_push);
  module_.selected_function_id_to_names_.emplace(rx_vec_push.func_id_,
                                                 "rx_vec_push");
  module_.selected_function_name_to_function_id_.emplace("rx_vec_push",
                                                         rx_vec_push.func_id_);
  // vec_remove
  Function rx_vec_remove{
      .func_id_ = next_runtime_func_id,
      .return_type_id_ = module_.ir_type_table_.getOrCreateVoidType(),
      .arg_values_ = {newValue(ptr_type_id), newValue(int32_type_id),
                      newValue(ptr_type_id), newValue(int32_type_id)}};
  next_runtime_func_id++;
  module_.functions_.emplace(rx_vec_remove.func_id_, rx_vec_remove);
  module_.selected_function_id_to_names_.emplace(rx_vec_remove.func_id_,
                                                 "rx_vec_remove");
  module_.selected_function_name_to_function_id_.emplace(
      "rx_vec_remove", rx_vec_remove.func_id_);
  // __rx_alloc
  Function rx_alloc{
      .func_id_ = next_runtime_func_id,
      .return_type_id_ = ptr_type_id,
      .arg_values_ = {newValue(int32_type_id), newValue(int32_type_id)}};
  next_runtime_func_id++;
  module_.functions_.emplace(rx_alloc.func_id_, rx_alloc);
  module_.selected_function_id_to_names_.emplace(rx_alloc.func_id_,
                                                 "__rx_alloc");
  module_.selected_function_name_to_function_id_.emplace("__rx_alloc",
                                                         rx_alloc.func_id_);
}

void IRGenerator::registerStruct(semantic::SemanticContext &semantic_ctx)
{
  for (StructId struct_id = 0; struct_id < semantic_ctx.structs_.size();
       struct_id++)
  {
    const semantic::StructInfo &struct_info = semantic_ctx.structs_[struct_id];
    semantic::TypeId semantic_type_id = struct_info.type_id_.value();
    IRTypeId ir_type_id = module_.ir_type_table_.createStructType(struct_id);
    semantic_type_id_to_ir_type_id_.emplace(semantic_type_id, ir_type_id);
  }
}

void IRGenerator::fillStructField(semantic::SemanticContext &semantic_ctx)
{
  for (StructId struct_id = 0; struct_id < semantic_ctx.structs_.size();
       struct_id++)
  {
    const semantic::StructInfo &struct_info = semantic_ctx.structs_[struct_id];
    Struct ir_struct;
    ir_struct.struct_id_ = struct_id;
    for (auto field_info : struct_info.members_)
    {
      IRTypeId ir_field_type_id = lowerType(field_info.type_id_, semantic_ctx);
      ir_struct.types_.push_back(ir_field_type_id);
    }
    // 加入module
    module_.structs_.emplace(struct_id, ir_struct);
  }
}

void IRGenerator::fillFunctionDef(semantic::SemanticContext &semantic_ctx)
{
  for (FunctionId function_id = 0; function_id < semantic_ctx.functions_.size();
       function_id++)
  {
    const semantic::FuncInfo &func_info = semantic_ctx.functions_[function_id];
    Function ir_function;
    ir_function.func_id_ = function_id;
    ir_function.return_type_id_ =
        lowerType(func_info.return_type_id_, semantic_ctx);
    if (func_info.self_param_)
    {
      IRTypeId self_type_id;
      if (func_info.self_param_.value().is_reference_)
      {
        self_type_id = module_.ir_type_table_.getOrCreatePointerType();
      }
      else
      {
        self_type_id =
            module_.ir_type_table_
                .getStructIRTypeId(func_info.owner_struct_id_.value())
                .value();
      }
      ir_function.arg_values_.push_back(newValue(self_type_id));
    }
    for (auto semantic_arg_type_id : func_info.args_type_id_)
    {
      IRTypeId ir_arg_type_id = lowerType(semantic_arg_type_id, semantic_ctx);
      ir_function.arg_values_.push_back(newValue(ir_arg_type_id));
    }
    module_.functions_.emplace(function_id, ir_function);
    if (func_info.is_builtin_)
    {
      module_.selected_function_id_to_names_.emplace(function_id,
                                                     func_info.name_);
      module_.selected_function_name_to_function_id_.emplace(func_info.name_,
                                                             function_id);
    }
  }
}

Value IRGenerator::newValue(IRTypeId type_id)
{
  return module_.newValue(type_id);
}

BlockId IRGenerator::newBlock()
{
  assert(current_function_id_.has_value());
  auto &function = module_.functions_.at(current_function_id_.value());
  BlockId block_id = module_.newBlockId();
  function.basic_blocks_.push_back(
      BasicBlock{.block_id_ = block_id, .instructions_ = {}});
  return block_id;
}

BasicBlock &IRGenerator::getBlock(BlockId block_id)
{
  assert(current_function_id_.has_value());
  auto &function = module_.functions_.at(current_function_id_.value());
  for (auto &block : function.basic_blocks_)
  {
    if (block.block_id_ == block_id)
    {
      return block;
    }
  }
}

BasicBlock &IRGenerator::getCurrentBlock()
{
  assert(current_function_id_.has_value());
  assert(current_block_index_.has_value());
  auto &function = module_.functions_.at(current_function_id_.value());
  return function.basic_blocks_.at(current_block_index_.value());
}

bool IRGenerator::isCurrentBlockTerminated()
{
  const auto &block = getCurrentBlock();
  if (block.instructions_.empty())
  {
    return false;
  }
  const Instruction &instruction = block.instructions_.back();
  return std::holds_alternative<JumpInst>(instruction) ||
         std::holds_alternative<BranchInst>(instruction) ||
         std::holds_alternative<ReturnInst>(instruction);
}

void IRGenerator::setInsertPoint(BlockId block_id)
{
  assert(current_function_id_.has_value());
  auto &function = module_.functions_.at(current_function_id_.value());
  for (std::size_t block_index = 0; block_index < function.basic_blocks_.size();
       block_index++)
  {
    if (function.basic_blocks_[block_index].block_id_ == block_id)
    {
      current_block_id_ = block_id;
      current_block_index_ = block_index;
      return;
    }
  }
}

void IRGenerator::emit(Instruction instruction)
{
  assert(!isCurrentBlockTerminated());
  getCurrentBlock().instructions_.push_back(std::move(instruction));
}

ExprResult IRGenerator::generateExpr(const Expr *expr,
                                     semantic::SemanticContext &semantic_ctx)
{
  ExprResult result;
  if (auto literal_expr = dynamic_cast<const LiteralExpr *>(expr))
  {
    result = generateLiteralExpr(literal_expr, semantic_ctx);
  }
  else if (auto unit_expr = dynamic_cast<const UnitExpr *>(expr))
  {
    result = generateUnitExpr(unit_expr, semantic_ctx);
  }
  else if (auto path_expr = dynamic_cast<const PathExpr *>(expr))
  {
    result = generatePathExpr(path_expr, semantic_ctx);
  }
  else if (auto array_expr = dynamic_cast<const ArrayExpr *>(expr))
  {
    result = generateArrayExpr(array_expr, semantic_ctx);
  }
  else if (auto struct_expr = dynamic_cast<const StructExpr *>(expr))
  {
    result = generateStructExpr(struct_expr, semantic_ctx);
  }
  else if (auto block_expr = dynamic_cast<const BlockExpr *>(expr))
  {
    result = generateBlockExpr(block_expr, semantic_ctx);
  }
  else if (auto if_expr = dynamic_cast<const IfExpr *>(expr))
  {
    result = generateIfExpr(if_expr, semantic_ctx);
  }
  else if (auto loop_expr = dynamic_cast<const LoopExpr *>(expr))
  {
    result = generateLoopExpr(loop_expr, semantic_ctx);
  }
  else if (auto while_expr = dynamic_cast<const WhileExpr *>(expr))
  {
    result = generateWhileExpr(while_expr, semantic_ctx);
  }
  else if (auto break_expr = dynamic_cast<const BreakExpr *>(expr))
  {
    result = generateBreakExpr(break_expr, semantic_ctx);
  }
  else if (auto return_expr = dynamic_cast<const ReturnExpr *>(expr))
  {
    result = generateReturnExpr(return_expr, semantic_ctx);
  }
  else if (auto continue_expr = dynamic_cast<const ContinueExpr *>(expr))
  {
    result = generateContinueExpr(continue_expr, semantic_ctx);
  }
  else if (auto unary_expr = dynamic_cast<const UnaryExpr *>(expr))
  {
    result = generateUnaryExpr(unary_expr, semantic_ctx);
  }
  else if (auto binary_expr = dynamic_cast<const BinaryExpr *>(expr))
  {
    result = generateBinaryExpr(binary_expr, semantic_ctx);
  }
  else if (auto assign_expr = dynamic_cast<const AssignExpr *>(expr))
  {
    result = generateAssignExpr(assign_expr, semantic_ctx);
  }
  else if (auto cast_expr = dynamic_cast<const CastExpr *>(expr))
  {
    result = generateCastExpr(cast_expr, semantic_ctx);
  }
  else if (auto call_expr = dynamic_cast<const CallExpr *>(expr))
  {
    result = generateCallExpr(call_expr, semantic_ctx);
  }
  else if (auto index_expr = dynamic_cast<const IndexExpr *>(expr))
  {
    result = generateIndexExpr(index_expr, semantic_ctx);
  }
  else if (auto member_expr = dynamic_cast<const MemberExpr *>(expr))
  {
    result = generateMemberExpr(member_expr, semantic_ctx);
  }
  else if (auto method_call_expr = dynamic_cast<const MethodCallExpr *>(expr))
  {
    result = generateMethodCallExpr(method_call_expr, semantic_ctx);
  }
  if (result.terminated_)
  {
    return result;
  }
  // 处理隐式转换
  if (result.operand_.has_value())
  {
    const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(expr);
    result.operand_ = applyCoercion(result.operand_.value(), expr_info);
  }
  return result;
}

ExprResult IRGenerator::getPlaceAddress(const Expr *expr,
                                        semantic::SemanticContext &semantic_ctx)
{
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(expr);
  // x
  if (auto path_expr = dynamic_cast<const PathExpr *>(expr))
  {
    if (expr_info.local_id_.has_value())
    {
      return ExprResult{.terminated_ = false,
                        .operand_ =
                            localid_to_place_.at(expr_info.local_id_.value())};
    }
  }
  // *p
  if (auto unary_expr = dynamic_cast<const UnaryExpr *>(expr))
  {
    if (unary_expr->op_ == UnaryOperator::Dereference)
    {
      return generateExpr(unary_expr->expr_.get(), semantic_ctx);
    }
  }
  // s.field 和 a[i]
  const auto *member_expr = dynamic_cast<const MemberExpr *>(expr);
  const auto *index_expr = dynamic_cast<const IndexExpr *>(expr);
  if (member_expr || index_expr)
  {
    const Expr *base;
    if (member_expr)
    {
      base = member_expr->base_.get();
    }
    else
    {
      base = index_expr->base_.get();
    }
    ExprResult base_result;
    if (expr_info.base_derefs_.empty())
    {
      base_result = getPlaceAddress(base, semantic_ctx);
    }
    else
    {
      base_result = generateExpr(base, semantic_ctx);
    }
    // base 终止
    if (base_result.terminated_)
    {
      return base_result;
    }
    Value base_ptr = *std::get_if<Value>(&base_result.operand_.value());
    semantic::TypeId base_type_id =
        semantic_ctx.expr_to_exprinfos_.at(base).type_id_;
    IRTypeId ptr_type_id = module_.ir_type_table_.getOrCreatePointerType();
    // base_ptr为指向base的地址，base_type_id为地址内的变量类型
    // 第一层地址已由 generateExpr 得到，只更新类型
    if (!expr_info.base_derefs_.empty())
    {
      base_type_id = getDereferencedTypeId(
          base_type_id, expr_info.base_derefs_[0], semantic_ctx);
      // 后续每层读取指针，并更新类型
      for (std::size_t i = 1; i < expr_info.base_derefs_.size(); i++)
      {
        // load出的是一个ptr
        base_ptr = emitLoad(ptr_type_id, base_ptr);
        base_type_id = getDereferencedTypeId(
            base_type_id, expr_info.base_derefs_[i], semantic_ctx);
      }
    }
    // 最后 base_type_id 为结构体、数组或 Vec 类型, base_ptr为指向其的指针
    IRTypeId index_type_id =
        module_.ir_type_table_.getOrCreateIntegerType(32); // i32
    std::vector<Operand> indices;
    indices.push_back(IntegerConst{
        .value_ = 0,
        .type_id_ = index_type_id}); // 第一个以struct或array为单位，不动
    // member字段号已记录
    if (member_expr)
    {
      indices.push_back(IntegerConst{.value_ = expr_info.member_id_.value(),
                                     .type_id_ = index_type_id});
    }
    // index需计算
    else
    {
      ExprResult index_result =
          generateExpr(index_expr->index_.get(), semantic_ctx);
      if (index_result.terminated_)
      {
        return index_result;
      }
      if (const auto *vec_type = dynamic_cast<const semantic::VecSemType *>(
              &semantic_ctx.getType(base_type_id)))
      {
        // 先得到 vec 的 data
        indices.push_back(IntegerConst{.value_ = 0, .type_id_ = index_type_id});
        IRTypeId vec_type_id = lowerType(base_type_id, semantic_ctx);
        Value data_addr =
            emitGetElementPtr(vec_type_id, base_ptr, std::move(indices));
        Value data_ptr = emitLoad(ptr_type_id, data_addr);
        IRTypeId element_type_id =
            lowerType(vec_type->element_type_id_, semantic_ctx);
        Value element_addr = emitGetElementPtr(element_type_id, data_ptr,
                                               {index_result.operand_.value()});
        return ExprResult{.terminated_ = false, .operand_ = element_addr};
      }
      indices.push_back(index_result.operand_.value());
    }
    Value result = emitGetElementPtr(lowerType(base_type_id, semantic_ctx),
                                     base_ptr, std::move(indices));
    return ExprResult{.terminated_ = false, .operand_ = result};
  }
  // 值表达式临时物化一个地址
  ExprResult result = generateExpr(expr, semantic_ctx);
  if (result.terminated_)
  {
    return result;
  }
  Operand operand = result.operand_.value();
  Value addr = emitAlloca(getOperandTypeId(operand));
  emitStore(operand, addr);
  return ExprResult{.terminated_ = false, .operand_ = addr};
}

ExprResult
IRGenerator::generateStructExpr(const StructExpr *struct_expr,
                                semantic::SemanticContext &semantic_ctx)
{
  std::vector<Operand> fields;
  // 字段初始化按源码顺序求值
  for (const auto &field : struct_expr->struct_fields_)
  {
    ExprResult field_result = generateExpr(field.expr_.get(), semantic_ctx);
    // 有一表达式终止则直接返回
    if (field_result.terminated_)
    {
      return field_result;
    }
    fields.push_back(field_result.operand_.value());
  }
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(struct_expr);
  IRTypeId struct_type_id = lowerType(expr_info.type_id_, semantic_ctx);
  Value struct_addr = emitAlloca(struct_type_id);
  IRTypeId index_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  for (std::size_t i = 0; i < fields.size(); i++)
  {
    std::vector<Operand> indices;
    indices.push_back(IntegerConst{.value_ = 0, .type_id_ = index_type_id});
    // 存储位置使用声明字段编号。
    indices.push_back(IntegerConst{.value_ = expr_info.struct_field_ids_[i],
                                   .type_id_ = index_type_id});
    Value field_addr =
        emitGetElementPtr(struct_type_id, struct_addr, std::move(indices));
    emitStore(fields[i], field_addr);
  }
  return ExprResult{.terminated_ = false,
                    .operand_ = emitLoad(struct_type_id, struct_addr)};
}

ExprResult
IRGenerator::generateArrayExpr(const ArrayExpr *array_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  if (array_expr->is_repeat_)
  {
    // 重复式
    ExprResult element_result =
        generateExpr(array_expr->repeat_expr_.get(), semantic_ctx);
    if (element_result.terminated_)
    {
      return element_result;
    }
    Operand element = element_result.operand_.value();
    const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(array_expr);
    const auto *array_type = dynamic_cast<const semantic::ArraySemType *>(
        &semantic_ctx.getType(expr_info.type_id_));
    IRTypeId array_type_id = lowerType(expr_info.type_id_, semantic_ctx);
    Value array_addr = emitAlloca(array_type_id);
    IRTypeId index_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    // store进去
    for (std::size_t i = 0; i < static_cast<std::size_t>(array_type->length_);
         i++)
    {
      std::vector<Operand> indices;
      indices.push_back(IntegerConst{.value_ = 0, .type_id_ = index_type_id});
      indices.push_back(IntegerConst{.value_ = i, .type_id_ = index_type_id});
      Value element_addr =
          emitGetElementPtr(array_type_id, array_addr, std::move(indices));
      emitStore(element, element_addr);
    }
    return ExprResult{.terminated_ = false,
                      .operand_ = emitLoad(array_type_id, array_addr)};
  }
  // 枚举式
  std::vector<Operand> elements;
  for (const auto &element_expr : array_expr->exprs_)
  {
    ExprResult element_result = generateExpr(element_expr.get(), semantic_ctx);
    if (element_result.terminated_)
    {
      return element_result;
    }
    elements.push_back(element_result.operand_.value());
  }
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(array_expr);
  IRTypeId array_type_id = lowerType(expr_info.type_id_, semantic_ctx);
  Value array_addr = emitAlloca(array_type_id);
  IRTypeId index_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  // 逐个store
  for (std::size_t i = 0; i < elements.size(); i++)
  {
    std::vector<Operand> indices;
    indices.push_back(IntegerConst{.value_ = 0, .type_id_ = index_type_id});
    indices.push_back(IntegerConst{.value_ = i, .type_id_ = index_type_id});
    Value element_addr =
        emitGetElementPtr(array_type_id, array_addr, std::move(indices));
    emitStore(elements[i], element_addr);
  }
  return ExprResult{.terminated_ = false,
                    .operand_ = emitLoad(array_type_id, array_addr)};
}

ExprResult
IRGenerator::generateLiteralExpr(const LiteralExpr *literal_expr,
                                 semantic::SemanticContext &semantic_ctx)
{
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(literal_expr);
  IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
  std::uint64_t value;
  if (literal_expr->is_int_)
  {
    value = literal_expr->int_value_;
  }
  else
  {
    value = literal_expr->bool_value_ ? 1 : 0;
  }
  return ExprResult{.terminated_ = false,
                    .operand_ =
                        IntegerConst{.value_ = value, .type_id_ = type_id}};
}

ExprResult
IRGenerator::generateUnitExpr(const UnitExpr *unit_expr,
                              semantic::SemanticContext &semantic_ctx)
{
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generatePathExpr(const PathExpr *path_expr,
                              semantic::SemanticContext &semantic_ctx)
{
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(path_expr);
  IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
  if (expr_info.local_id_.has_value())
  {
    Value place = localid_to_place_.at(expr_info.local_id_.value());
    return ExprResult{.terminated_ = false,
                      .operand_ = emitLoad(type_id, place)};
  }
  if (expr_info.const_id_.has_value())
  {
    const auto &const_info =
        semantic_ctx.constants_[expr_info.const_id_.value()];
    const auto &const_value = const_info.value_.value();
    std::uint64_t value;
    if (auto int_value = std::get_if<std::int64_t>(&const_value))
    {
      value = static_cast<std::uint64_t>(*int_value);
    }
    else
    {
      value = std::get<bool>(const_value) ? 1 : 0;
    }
    return ExprResult{.terminated_ = false,
                      .operand_ =
                          IntegerConst{.value_ = value, .type_id_ = type_id}};
  }
}

ExprResult
IRGenerator::generateBinaryExpr(const BinaryExpr *binary_expr,
                                semantic::SemanticContext &semantic_ctx)
{
  if (binary_expr->op_ == BinaryOperator::LogicalAnd ||
      binary_expr->op_ == BinaryOperator::LogicalOr)
  {
    return generateLogicalExpr(binary_expr, semantic_ctx);
  }
  else if (binary_expr->op_ == BinaryOperator::Equal ||
           binary_expr->op_ == BinaryOperator::NotEqual)
  {
    return generateEqualityExpr(binary_expr, semantic_ctx);
  }
  else if (binary_expr->op_ == BinaryOperator::Less ||
           binary_expr->op_ == BinaryOperator::LessEqual ||
           binary_expr->op_ == BinaryOperator::Greater ||
           binary_expr->op_ == BinaryOperator::GreaterEqual)
  {
    return generateOrderingExpr(binary_expr, semantic_ctx);
  }
  else if (binary_expr->op_ == BinaryOperator::Add ||
           binary_expr->op_ == BinaryOperator::Subtract ||
           binary_expr->op_ == BinaryOperator::Multiply ||
           binary_expr->op_ == BinaryOperator::Divide ||
           binary_expr->op_ == BinaryOperator::Remainder)
  {
    return generateArithmeticExpr(binary_expr, semantic_ctx);
  }
  else if (binary_expr->op_ == BinaryOperator::BitAnd ||
           binary_expr->op_ == BinaryOperator::BitOr ||
           binary_expr->op_ == BinaryOperator::BitXor)
  {
    return generateBitwiseExpr(binary_expr, semantic_ctx);
  }
  else if (binary_expr->op_ == BinaryOperator::ShiftLeft ||
           binary_expr->op_ == BinaryOperator::ShiftRight)
  {
    return generateShiftExpr(binary_expr, semantic_ctx);
  }
  else
  {
    throw std::logic_error("Unsupported binary operator");
  }
}

ExprResult
IRGenerator::generateShiftExpr(const BinaryExpr *binary_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  ExprResult lhs_result = generateExpr(binary_expr->lhs_.get(), semantic_ctx);
  if (lhs_result.terminated_)
  {
    return lhs_result;
  }
  ExprResult rhs_result = generateExpr(binary_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  Operand lhs_operand = lhs_result.operand_.value();
  Operand rhs_operand = rhs_result.operand_.value();
  const auto &lhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->lhs_.get());
  const auto &rhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->rhs_.get());
  semantic::TypeId lhs_type_id = lhs_info.type_id_;
  semantic::TypeId rhs_type_id = rhs_info.type_id_;
  // 解引用
  while (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
             &semantic_ctx.getType(lhs_type_id)))
  {
    lhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&lhs_operand);
    lhs_operand = emitLoad(lowerType(lhs_type_id, semantic_ctx), *ptr);
  }
  while (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
             &semantic_ctx.getType(rhs_type_id)))
  {
    rhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&rhs_operand);
    rhs_operand = emitLoad(lowerType(rhs_type_id, semantic_ctx), *ptr);
  }
  bool is_signed = false;
  const auto &scalar_type = semantic_ctx.getType(lhs_type_id);
  // 是否有符号由lhs决定
  if (auto integer_type =
          dynamic_cast<const semantic::IntegerSemType *>(&scalar_type))
  {
    is_signed = integer_type->integer_type_ == IntegerType::I32 ||
                integer_type->integer_type_ == IntegerType::ISize;
  }
  BinaryOp op;
  // 移位运算
  rhs_operand = emitBinary(
      BinaryOp::BitAnd, rhs_operand,
      IntegerConst{.value_ = 31, .type_id_ = getOperandTypeId(rhs_operand)});
  if (binary_expr->op_ == BinaryOperator::ShiftLeft)
  {
    op = BinaryOp::ShiftLeft;
  }
  else if (is_signed)
  {
    op = BinaryOp::ArithmeticShiftRight;
  }
  else
  {
    op = BinaryOp::LogicalShiftRight;
  }
  return ExprResult{.terminated_ = false,
                    .operand_ = emitBinary(op, lhs_operand, rhs_operand)};
}

ExprResult
IRGenerator::generateBitwiseExpr(const BinaryExpr *binary_expr,
                                 semantic::SemanticContext &semantic_ctx)
{
  ExprResult lhs_result = generateExpr(binary_expr->lhs_.get(), semantic_ctx);
  if (lhs_result.terminated_)
  {
    return lhs_result;
  }
  ExprResult rhs_result = generateExpr(binary_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  Operand lhs_operand = lhs_result.operand_.value();
  Operand rhs_operand = rhs_result.operand_.value();
  const auto &lhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->lhs_.get());
  const auto &rhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->rhs_.get());
  semantic::TypeId lhs_type_id = lhs_info.type_id_;
  semantic::TypeId rhs_type_id = rhs_info.type_id_;
  // &T
  if (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
          &semantic_ctx.getType(lhs_type_id)))
  {
    lhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&lhs_operand);
    lhs_operand = emitLoad(lowerType(lhs_type_id, semantic_ctx), *ptr);
  }
  if (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
          &semantic_ctx.getType(rhs_type_id)))
  {
    rhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&rhs_operand);
    rhs_operand = emitLoad(lowerType(rhs_type_id, semantic_ctx), *ptr);
  }
  BinaryOp op;
  // 按位运算
  if (binary_expr->op_ == BinaryOperator::BitAnd)
  {
    op = BinaryOp::BitAnd;
  }
  else if (binary_expr->op_ == BinaryOperator::BitOr)
  {
    op = BinaryOp::BitOr;
  }
  else
  {
    op = BinaryOp::BitXor;
  }
  return ExprResult{.terminated_ = false,
                    .operand_ = emitBinary(op, lhs_operand, rhs_operand)};
}

ExprResult
IRGenerator::generateArithmeticExpr(const BinaryExpr *binary_expr,
                                    semantic::SemanticContext &semantic_ctx)
{
  ExprResult lhs_result = generateExpr(binary_expr->lhs_.get(), semantic_ctx);
  if (lhs_result.terminated_)
  {
    return lhs_result;
  }
  ExprResult rhs_result = generateExpr(binary_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  Operand lhs_operand = lhs_result.operand_.value();
  Operand rhs_operand = rhs_result.operand_.value();
  const auto &lhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->lhs_.get());
  const auto &rhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->rhs_.get());
  semantic::TypeId lhs_type_id = lhs_info.type_id_;
  semantic::TypeId rhs_type_id = rhs_info.type_id_;
  // &T
  if (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
          &semantic_ctx.getType(lhs_type_id)))
  {
    lhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&lhs_operand);
    lhs_operand = emitLoad(lowerType(lhs_type_id, semantic_ctx), *ptr);
  }
  if (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
          &semantic_ctx.getType(rhs_type_id)))
  {
    rhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&rhs_operand);
    rhs_operand = emitLoad(lowerType(rhs_type_id, semantic_ctx), *ptr);
  }
  bool is_signed = false;
  const auto &scalar_type = semantic_ctx.getType(lhs_type_id);
  // 是否有符号由lhs决定，由于左右类型一样
  if (auto integer_type =
          dynamic_cast<const semantic::IntegerSemType *>(&scalar_type))
  {
    is_signed = integer_type->integer_type_ == IntegerType::I32 ||
                integer_type->integer_type_ == IntegerType::ISize;
  }
  BinaryOp op;
  // 算术运算
  if (binary_expr->op_ == BinaryOperator::Add)
  {
    op = BinaryOp::Add;
  }
  else if (binary_expr->op_ == BinaryOperator::Subtract)
  {
    op = BinaryOp::Sub;
  }
  else if (binary_expr->op_ == BinaryOperator::Multiply)
  {
    op = BinaryOp::Mul;
  }
  else if (binary_expr->op_ == BinaryOperator::Divide)
  {
    if (is_signed)
    {
      op = BinaryOp::SignedDiv;
    }
    else
    {
      op = BinaryOp::UnsignedDiv;
    }
  }
  else
  {
    if (is_signed)
    {
      op = BinaryOp::SignedRem;
    }
    else
    {
      op = BinaryOp::UnsignedRem;
    }
  }
  return ExprResult{.terminated_ = false,
                    .operand_ = emitBinary(op, lhs_operand, rhs_operand)};
}

ExprResult
IRGenerator::generateOrderingExpr(const BinaryExpr *binary_expr,
                                  semantic::SemanticContext &semantic_ctx)
{
  ExprResult lhs_result = generateExpr(binary_expr->lhs_.get(), semantic_ctx);
  if (lhs_result.terminated_)
  {
    return lhs_result;
  }
  ExprResult rhs_result = generateExpr(binary_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  Operand lhs_operand = lhs_result.operand_.value();
  Operand rhs_operand = rhs_result.operand_.value();
  const auto &lhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->lhs_.get());
  const auto &rhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->rhs_.get());
  semantic::TypeId lhs_type_id = lhs_info.type_id_;
  semantic::TypeId rhs_type_id = rhs_info.type_id_;
  // 解引用
  while (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
             &semantic_ctx.getType(lhs_type_id)))
  {
    lhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&lhs_operand);
    lhs_operand = emitLoad(lowerType(lhs_type_id, semantic_ctx), *ptr);
  }
  while (auto reference_type = dynamic_cast<const semantic::ReferenceSemType *>(
             &semantic_ctx.getType(rhs_type_id)))
  {
    rhs_type_id = reference_type->inner_type_id_;
    auto ptr = std::get_if<Value>(&rhs_operand);
    rhs_operand = emitLoad(lowerType(rhs_type_id, semantic_ctx), *ptr);
  }
  bool is_signed = false;
  const auto &scalar_type = semantic_ctx.getType(lhs_type_id);
  // 是否有符号由lhs决定
  if (auto integer_type =
          dynamic_cast<const semantic::IntegerSemType *>(&scalar_type))
  {
    is_signed = integer_type->integer_type_ == IntegerType::I32 ||
                integer_type->integer_type_ == IntegerType::ISize;
  }
  CompareOp compare_op;
  // 大小比较，bool 使用无符号比较，false 小于 true
  if (binary_expr->op_ == BinaryOperator::Less)
  {
    if (is_signed)
    {
      compare_op = CompareOp::SignedLess;
    }
    else
    {
      compare_op = CompareOp::UnsignedLess;
    }
  }
  else if (binary_expr->op_ == BinaryOperator::LessEqual)
  {
    if (is_signed)
    {
      compare_op = CompareOp::SignedLessEqual;
    }
    else
    {
      compare_op = CompareOp::UnsignedLessEqual;
    }
  }
  else if (binary_expr->op_ == BinaryOperator::Greater)
  {
    if (is_signed)
    {
      compare_op = CompareOp::SignedGreater;
    }
    else
    {
      compare_op = CompareOp::UnsignedGreater;
    }
  }
  else
  {
    if (is_signed)
    {
      compare_op = CompareOp::SignedGreaterEqual;
    }
    else
    {
      compare_op = CompareOp::UnsignedGreaterEqual;
    }
  }
  return ExprResult{.terminated_ = false,
                    .operand_ =
                        emitCompare(compare_op, lhs_operand, rhs_operand)};
}

ExprResult
IRGenerator::generateContinueExpr(const ContinueExpr *continue_expr,
                                  semantic::SemanticContext &semantic_ctx)
{
  emitJump(loop_stack_.back().continue_block_id_);
  return ExprResult{.terminated_ = true, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateBreakExpr(const BreakExpr *break_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  ExprResult value_result;
  if (break_expr->value_)
  {
    value_result = generateExpr(break_expr->value_.get(), semantic_ctx);
    if (value_result.terminated_)
    {
      return value_result;
    }
  }
  // 操作数可能包含嵌套循环，生成完后再取得当前循环上下文
  auto &context = loop_stack_.back();
  if (!context.break_block_id_.has_value())
  {
    // loop中第一次能跳出去，创建loop_out
    context.break_block_id_ = newBlock();
  }
  if (value_result.operand_.has_value())
  {
    // 有返回值，且真能break出去
    context.break_incomings_.push_back(
        PhiIncoming{.block_id_ = getCurrentBlock().block_id_,
                    .operand_ = value_result.operand_.value()});
  }
  // jump到loop_out
  emitJump(context.break_block_id_.value());
  return ExprResult{.terminated_ = true, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateLoopExpr(const LoopExpr *loop_expr,
                              semantic::SemanticContext &semantic_ctx)
{
  BlockId loop_body_block_id = newBlock();
  emitJump(loop_body_block_id);
  loop_stack_.push_back(LoopContext{.continue_block_id_ = loop_body_block_id,
                                    .break_block_id_ = std::nullopt,
                                    .break_incomings_ = {}});
  setInsertPoint(loop_body_block_id);
  ExprResult body_result =
      generateExpr(loop_expr->block_expr_.get(), semantic_ctx);
  if (!body_result.terminated_)
  {
    emitJump(loop_body_block_id);
  }
  LoopContext context = std::move(loop_stack_.back());
  loop_stack_.pop_back();
  if (!context.break_block_id_.has_value())
  {
    // 没创建loop_out，说明根本没跳出来过，返回终止
    return ExprResult{.terminated_ = true, .operand_ = std::nullopt};
  }
  setInsertPoint(context.break_block_id_.value());
  if (context.break_incomings_.empty())
  {
    // 返回都是unit
    return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
  }
  if (context.break_incomings_.size() == 1)
  {
    // 一个break不用创建phi
    return ExprResult{.terminated_ = false,
                      .operand_ = context.break_incomings_[0].operand_};
  }
  IRTypeId type_id = getOperandTypeId(context.break_incomings_[0].operand_);
  return ExprResult{.terminated_ = false,
                    .operand_ =
                        emitPhi(type_id, std::move(context.break_incomings_))};
}

ExprResult
IRGenerator::generateWhileExpr(const WhileExpr *while_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  BlockId condition_block_id = newBlock();
  emitJump(condition_block_id);
  setInsertPoint(condition_block_id);
  ExprResult condition_result =
      generateExpr(while_expr->condition_expr_.get(), semantic_ctx);
  if (condition_result.terminated_)
  {
    return condition_result;
  }
  BlockId body_block_id = newBlock();
  BlockId out_block_id = newBlock();
  emitBranch(condition_result.operand_.value(), body_block_id, out_block_id);
  loop_stack_.push_back(LoopContext{.continue_block_id_ = condition_block_id,
                                    .break_block_id_ = out_block_id,
                                    .break_incomings_ = {}});
  setInsertPoint(body_block_id);
  ExprResult body_result =
      generateExpr(while_expr->block_expr_.get(), semantic_ctx);
  if (!body_result.terminated_)
  {
    emitJump(condition_block_id);
  }
  loop_stack_.pop_back();
  // 只有block终止没事，可以直接跳到out块，while返回unit
  setInsertPoint(out_block_id);
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

ExprResult IRGenerator::generateIfExpr(const IfExpr *if_expr,
                                       semantic::SemanticContext &semantic_ctx)
{
  ExprResult condition_result =
      generateExpr(if_expr->condition_expr_.get(), semantic_ctx);
  if (condition_result.terminated_)
  {
    return condition_result;
  }
  if (if_expr->has_else_)
  {
    BlockId then_block_id = newBlock();
    BlockId else_block_id = newBlock();
    emitBranch(condition_result.operand_.value(), then_block_id, else_block_id);
    // then
    setInsertPoint(then_block_id);
    ExprResult then_result =
        generateExpr(if_expr->block_expr_.get(), semantic_ctx);
    BlockId then_end_block_id = getCurrentBlock().block_id_;
    // else or else if
    setInsertPoint(else_block_id);
    ExprResult else_result;
    if (if_expr->is_else_if_)
    {
      else_result = generateExpr(if_expr->else_if_expr_.get(), semantic_ctx);
    }
    else
    {
      else_result = generateExpr(if_expr->else_block_expr_.get(), semantic_ctx);
    }
    BlockId else_end_block_id = getCurrentBlock().block_id_;
    // 都终止则不生成 merge
    if (then_result.terminated_ && else_result.terminated_)
    {
      return ExprResult{.terminated_ = true, .operand_ = std::nullopt};
    }
    // 至少一侧正常结束时，才创建合并块
    BlockId merge_block_id = newBlock();
    if (!then_result.terminated_)
    {
      setInsertPoint(then_end_block_id);
      emitJump(merge_block_id);
    }
    if (!else_result.terminated_)
    {
      setInsertPoint(else_end_block_id);
      emitJump(merge_block_id);
    }
    setInsertPoint(merge_block_id);
    // 只有一侧正常结束，直接转发该侧结果
    if (then_result.terminated_)
    {
      return else_result;
    }
    if (else_result.terminated_)
    {
      return then_result;
    }
    // 若block有值
    if (then_result.operand_.has_value())
    {
      std::vector<PhiIncoming> incomings;
      incomings.push_back(
          PhiIncoming{.block_id_ = then_end_block_id,
                      .operand_ = then_result.operand_.value()});
      incomings.push_back(
          PhiIncoming{.block_id_ = else_end_block_id,
                      .operand_ = else_result.operand_.value()});
      IRTypeId type_id = getOperandTypeId(then_result.operand_.value());
      return ExprResult{.terminated_ = false,
                        .operand_ = emitPhi(type_id, std::move(incomings))};
    }
    // 无值则返回 unit
    return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
  }
  // 无 else
  BlockId then_block_id = newBlock();
  BlockId merge_block_id = newBlock();
  emitBranch(condition_result.operand_.value(), then_block_id, merge_block_id);
  setInsertPoint(then_block_id);
  ExprResult then_result =
      generateExpr(if_expr->block_expr_.get(), semantic_ctx);
  // then 不终止需要最后 jump 回 merge
  if (!then_result.terminated_)
  {
    emitJump(merge_block_id);
  }
  // 最后返回merge块，无else时结果为unit
  setInsertPoint(merge_block_id);
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateLogicalExpr(const BinaryExpr *binary_expr,
                                 semantic::SemanticContext &semantic_ctx)
{
  ExprResult lhs_result = generateExpr(binary_expr->lhs_.get(), semantic_ctx);
  if (lhs_result.terminated_)
  {
    return lhs_result;
  }
  IRTypeId bool_type_id = module_.ir_type_table_.getOrCreateIntegerType(1);
  BlockId lhs_end_block_id = getCurrentBlock().block_id_;
  BlockId rhs_block_id = newBlock();
  BlockId merge_block_id = newBlock();
  std::uint64_t short_value;
  if (binary_expr->op_ == BinaryOperator::LogicalAnd)
  {
    short_value = 0;
    emitBranch(lhs_result.operand_.value(), rhs_block_id, merge_block_id);
  }
  else
  {
    short_value = 1;
    emitBranch(lhs_result.operand_.value(), merge_block_id, rhs_block_id);
  }
  Operand short_operand =
      IntegerConst{.value_ = short_value, .type_id_ = bool_type_id};
  // rhs block
  setInsertPoint(rhs_block_id);
  ExprResult rhs_result = generateExpr(binary_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    // 只有一边终止，不算总体终止，然后之后继续写merge块
    setInsertPoint(merge_block_id);
    return ExprResult{.terminated_ = false, .operand_ = short_operand};
  }
  // 可能会出现右侧生成了很多个block，需要知道现在在哪个block
  BlockId rhs_end_block_id = getCurrentBlock().block_id_;
  emitJump(merge_block_id);
  setInsertPoint(merge_block_id);
  std::vector<PhiIncoming> incomings;
  incomings.push_back(
      PhiIncoming{.block_id_ = lhs_end_block_id, .operand_ = short_operand});
  incomings.push_back(PhiIncoming{.block_id_ = rhs_end_block_id,
                                  .operand_ = rhs_result.operand_.value()});
  return ExprResult{.terminated_ = false,
                    .operand_ = emitPhi(bool_type_id, std::move(incomings))};
}

ExprResult
IRGenerator::generateEqualityExpr(const BinaryExpr *binary_expr,
                                  semantic::SemanticContext &semantic_ctx)
{
  ExprResult lhs_result = generateExpr(binary_expr->lhs_.get(), semantic_ctx);
  if (lhs_result.terminated_)
  {
    return lhs_result;
  }
  ExprResult rhs_result = generateExpr(binary_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  Operand lhs_operand = lhs_result.operand_.value();
  Operand rhs_operand = rhs_result.operand_.value();
  const auto &lhs_info =
      semantic_ctx.expr_to_exprinfos_.at(binary_expr->lhs_.get());
  Operand result = generateEquality(lhs_info.type_id_, lhs_operand, rhs_operand,
                                    semantic_ctx);
  if (binary_expr->op_ == BinaryOperator::NotEqual)
  {
    // != 结果取反
    result = emitBinary(
        BinaryOp::BitXor, result,
        IntegerConst{.value_ = 1, .type_id_ = getOperandTypeId(result)});
  }
  return ExprResult{.terminated_ = false, .operand_ = result};
}

ExprResult
IRGenerator::generateAssignExpr(const AssignExpr *assign_expr,
                                semantic::SemanticContext &semantic_ctx)
{
  if (assign_expr->op_ != AssignmentOperator::Assign)
  {
    // 复合赋值
    return generateCompoundAssignExpr(assign_expr, semantic_ctx);
  }
  // 普通赋值 =
  ExprResult rhs_result = generateExpr(assign_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  ExprResult place_result =
      getPlaceAddress(assign_expr->lhs_.get(), semantic_ctx);
  if (place_result.terminated_)
  {
    return place_result;
  }
  auto rhs_ptr = std::get_if<Value>(&place_result.operand_.value());
  emitStore(rhs_result.operand_.value(), *rhs_ptr);
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateCompoundAssignExpr(const AssignExpr *assign_expr,
                                        semantic::SemanticContext &semantic_ctx)
{
  // 求rhs与lhs_place
  ExprResult rhs_result = generateExpr(assign_expr->rhs_.get(), semantic_ctx);
  if (rhs_result.terminated_)
  {
    return rhs_result;
  }
  ExprResult place_result =
      getPlaceAddress(assign_expr->lhs_.get(), semantic_ctx);
  if (place_result.terminated_)
  {
    return place_result;
  }
  auto rhs_ptr = std::get_if<Value>(&place_result.operand_.value());
  Operand rhs_operand = rhs_result.operand_.value();
  const auto &lhs_info =
      semantic_ctx.expr_to_exprinfos_.at(assign_expr->lhs_.get());
  IRTypeId type_id = lowerType(lhs_info.type_id_, semantic_ctx);
  Operand lhs_operand = emitLoad(type_id, *rhs_ptr);
  const auto &rhs_info =
      semantic_ctx.expr_to_exprinfos_.at(assign_expr->rhs_.get());
  const auto &rhs_type = semantic_ctx.getType(rhs_info.type_id_);
  if (auto reference_type =
          dynamic_cast<const semantic::ReferenceSemType *>(&rhs_type))
  {
    // 若为&T，load 出 T
    auto rhs_ptr = std::get_if<Value>(&rhs_operand);
    rhs_operand = emitLoad(
        lowerType(reference_type->inner_type_id_, semantic_ctx), *rhs_ptr);
  }
  // 由语义type决定是否是有符号运算
  bool is_signed = false;
  const auto &lhs_type = semantic_ctx.getType(lhs_info.type_id_);
  if (auto integer_type =
          dynamic_cast<const semantic::IntegerSemType *>(&lhs_type))
  {
    is_signed = integer_type->integer_type_ == IntegerType::I32 ||
                integer_type->integer_type_ == IntegerType::ISize;
  }
  BinaryOp op;
  if (assign_expr->op_ == AssignmentOperator::AddAssign)
  {
    op = BinaryOp::Add;
  }
  else if (assign_expr->op_ == AssignmentOperator::SubtractAssign)
  {
    op = BinaryOp::Sub;
  }
  else if (assign_expr->op_ == AssignmentOperator::MultiplyAssign)
  {
    op = BinaryOp::Mul;
  }
  else if (assign_expr->op_ == AssignmentOperator::DivideAssign)
  {
    if (is_signed)
    {
      op = BinaryOp::SignedDiv;
    }
    else
    {
      op = BinaryOp::UnsignedDiv;
    }
  }
  else if (assign_expr->op_ == AssignmentOperator::RemainderAssign)
  {
    if (is_signed)
    {
      op = BinaryOp::SignedRem;
    }
    else
    {
      op = BinaryOp::UnsignedRem;
    }
  }
  else if (assign_expr->op_ == AssignmentOperator::BitAndAssign)
  {
    op = BinaryOp::BitAnd;
  }
  else if (assign_expr->op_ == AssignmentOperator::BitOrAssign)
  {
    op = BinaryOp::BitOr;
  }
  else if (assign_expr->op_ == AssignmentOperator::BitXorAssign)
  {
    op = BinaryOp::BitXor;
  }
  else
  {
    // 移位量只保留低 5 位，但还是 i32
    rhs_operand = emitBinary(
        BinaryOp::BitAnd, rhs_operand,
        IntegerConst{.value_ = 31, .type_id_ = getOperandTypeId(rhs_operand)});
    if (assign_expr->op_ == AssignmentOperator::ShiftLeftAssign)
    {
      op = BinaryOp::ShiftLeft;
    }
    else if (is_signed)
    {
      op = BinaryOp::ArithmeticShiftRight;
    }
    else
    {
      op = BinaryOp::LogicalShiftRight;
    }
  }
  Value result = emitBinary(op, lhs_operand, rhs_operand);
  emitStore(result, *rhs_ptr);
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateCastExpr(const CastExpr *cast_expr,
                              semantic::SemanticContext &semantic_ctx)
{
  ExprResult result = generateExpr(cast_expr->expr_.get(), semantic_ctx);
  if (result.terminated_)
  {
    return result;
  }
  const auto &operand_info =
      semantic_ctx.expr_to_exprinfos_.at(cast_expr->expr_.get());
  const auto &operand_type = semantic_ctx.getType(operand_info.type_id_);
  if (dynamic_cast<const semantic::BoolSemType *>(&operand_type))
  {
    const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(cast_expr);
    IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
    result.operand_ =
        emitCast(CastOp::ZeroExt, result.operand_.value(), type_id);
  }
  // 所有整数均为 i32，整数之间转换不用生成实际行
  return result;
}

ExprResult
IRGenerator::generateIndexExpr(const IndexExpr *index_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  ExprResult place_result = getPlaceAddress(index_expr, semantic_ctx);
  if (place_result.terminated_)
  {
    return place_result;
  }
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(index_expr);
  IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
  auto ptr = std::get_if<Value>(&place_result.operand_.value());
  return ExprResult{.terminated_ = false, .operand_ = emitLoad(type_id, *ptr)};
}

ExprResult
IRGenerator::generateMemberExpr(const MemberExpr *member_expr,
                                semantic::SemanticContext &semantic_ctx)
{
  ExprResult place_result = getPlaceAddress(member_expr, semantic_ctx);
  if (place_result.terminated_)
  {
    return place_result;
  }
  // load 出的 type
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(member_expr);
  IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
  auto ptr = std::get_if<Value>(&place_result.operand_.value());
  return ExprResult{.terminated_ = false, .operand_ = emitLoad(type_id, *ptr)};
}

ExprResult
IRGenerator::generateReturnExpr(const ReturnExpr *return_expr,
                                semantic::SemanticContext &semantic_ctx)
{
  if (return_expr->value_)
  {
    ExprResult result = generateExpr(return_expr->value_.get(), semantic_ctx);
    if (result.terminated_)
    {
      return result;
    }
    emitReturn(result.operand_);
  }
  else
  {
    emitReturn();
  }
  return ExprResult{.terminated_ = true, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateUnaryExpr(const UnaryExpr *unary_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  if (unary_expr->op_ == UnaryOperator::Borrow ||
      unary_expr->op_ == UnaryOperator::BorrowMut)
  {
    return getPlaceAddress(unary_expr->expr_.get(), semantic_ctx);
  }
  if (unary_expr->op_ == UnaryOperator::Dereference)
  {
    ExprResult place_result = getPlaceAddress(unary_expr, semantic_ctx);
    if (place_result.terminated_)
    {
      return place_result;
    }
    const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(unary_expr);
    IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
    auto ptr = std::get_if<Value>(&place_result.operand_.value());
    return ExprResult{.terminated_ = false,
                      .operand_ = emitLoad(type_id, *ptr)};
  }
  // -x 和 &x
  ExprResult operand_result =
      generateExpr(unary_expr->expr_.get(), semantic_ctx);
  if (operand_result.terminated_)
  {
    return operand_result;
  }
  Operand operand = operand_result.operand_.value();
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(unary_expr);
  IRTypeId type_id = lowerType(expr_info.type_id_, semantic_ctx);
  const auto &operand_info =
      semantic_ctx.expr_to_exprinfos_.at(unary_expr->expr_.get());
  const auto &operand_type = semantic_ctx.getType(operand_info.type_id_);
  if (dynamic_cast<const semantic::ReferenceSemType *>(&operand_type))
  {
    // &x, 此时operand为x_addr，需要load出x
    auto ptr = std::get_if<Value>(&operand);
    operand = emitLoad(type_id, *ptr);
  }
  Value result;
  if (unary_expr->op_ == UnaryOperator::Negate)
  {
    result = emitBinary(
        BinaryOp::Sub, IntegerConst{.value_ = 0, .type_id_ = type_id}, operand);
  }
  else
  {
    std::uint64_t mask = 0xffffffff;
    if (dynamic_cast<const semantic::BoolSemType *>(
            &semantic_ctx.getType(expr_info.type_id_)))
    {
      mask = 1;
    }
    result = emitBinary(BinaryOp::BitXor, operand,
                        IntegerConst{.value_ = mask, .type_id_ = type_id});
  }
  return ExprResult{.terminated_ = false, .operand_ = result};
}

ExprResult
IRGenerator::generateCallExpr(const CallExpr *call_expr,
                              semantic::SemanticContext &semantic_ctx)
{
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(call_expr);
  const auto &call_target = expr_info.call_target_.value();
  if (call_target.kind_ == semantic::CallTargetKind::Function)
  {
    std::vector<Operand> arguments;
    for (const auto &argument_expr : call_expr->arguments_)
    {
      ExprResult argument_result =
          generateExpr(argument_expr.get(), semantic_ctx);
      if (argument_result.terminated_)
      {
        return argument_result;
      }
      arguments.push_back(argument_result.operand_.value());
    }
    auto result =
        emitCall(call_target.function_id_.value(), std::move(arguments));
    if (result.has_value())
    {
      return ExprResult{.terminated_ = false, .operand_ = result.value()};
    }
    return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecNew)
  {
    IRTypeId ir_vec_type_id =
        lowerType(call_target.owner_type_id_.value(), semantic_ctx);
    Value vec_addr = emitAlloca(ir_vec_type_id);
    auto int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    std::vector<Operand> indices_0;
    indices_0.push_back(IntegerConst{0, int32_type_id});
    indices_0.push_back(IntegerConst{0, int32_type_id});
    auto value_addr_0 =
        emitGetElementPtr(ir_vec_type_id, vec_addr, std::move(indices_0));
    PtrConst null_ptr{.type_id_ =
                          module_.ir_type_table_.getOrCreatePointerType()};
    emitStore(null_ptr, value_addr_0);
    std::vector<Operand> indices_1;
    indices_1.push_back(IntegerConst{0, int32_type_id});
    indices_1.push_back(IntegerConst{1, int32_type_id});
    auto value_addr_1 =
        emitGetElementPtr(ir_vec_type_id, vec_addr, std::move(indices_1));
    emitStore(IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
              value_addr_1);
    std::vector<Operand> indices_2;
    indices_2.push_back(IntegerConst{0, int32_type_id});
    indices_2.push_back(IntegerConst{2, int32_type_id});
    auto value_addr_2 =
        emitGetElementPtr(ir_vec_type_id, vec_addr, std::move(indices_2));
    emitStore(IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
              value_addr_2);
    return ExprResult{.terminated_ = false,
                      .operand_ = emitLoad(ir_vec_type_id, vec_addr)};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecLen)
  {
    ExprResult receiver_result =
        generateExpr(call_expr->arguments_[0].get(), semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_addr = std::get<Value>(receiver_result.operand_.value());
    Value len =
        loadVecLen(vec_addr, call_target.owner_type_id_.value(), semantic_ctx);
    return ExprResult{.terminated_ = false, .operand_ = len};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecIsEmpty)
  {
    ExprResult receiver_result =
        generateExpr(call_expr->arguments_[0].get(), semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_addr = std::get<Value>(receiver_result.operand_.value());
    Value len =
        loadVecLen(vec_addr, call_target.owner_type_id_.value(), semantic_ctx);
    Value is_empty =
        emitCompare(CompareOp::Equal, len,
                    IntegerConst{.value_ = 0, .type_id_ = len.type_id_});
    return ExprResult{.terminated_ = false, .operand_ = is_empty};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecPush)
  {
    ExprResult receiver_result =
        generateExpr(call_expr->arguments_[0].get(), semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_struct_addr = std::get<Value>(receiver_result.operand_.value());
    ExprResult element_result =
        generateExpr(call_expr->arguments_[1].get(), semantic_ctx);
    if (element_result.terminated_)
    {
      return element_result;
    }
    emitVecPush(vec_struct_addr, element_result.operand_.value(),
                call_target.owner_type_id_.value(), semantic_ctx);
    return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecRemove)
  {
    ExprResult receiver_result =
        generateExpr(call_expr->arguments_[0].get(), semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_struct_addr = std::get<Value>(receiver_result.operand_.value());
    auto index_expr = call_expr->arguments_[1].get();
    auto index_result = generateExpr(index_expr, semantic_ctx);
    if (index_result.terminated_)
    {
      return index_result;
    }
    Value removed_value =
        emitVecRemove(vec_struct_addr, index_result.operand_.value(),
                      call_target.owner_type_id_.value(), semantic_ctx);
    return ExprResult{.terminated_ = false, .operand_ = removed_value};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::BoxNew)
  {
    ExprResult value =
        generateExpr(call_expr->arguments_[0].get(), semantic_ctx);
    if (value.terminated_)
    {
      return value;
    }
    auto int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    auto value_layout = getTypeLayout(getOperandTypeId(value.operand_.value()));
    IntegerConst size = {.value_ = value_layout.size_,
                         .type_id_ = int32_type_id};
    IntegerConst align = {.value_ = value_layout.align_,
                          .type_id_ = int32_type_id};
    FunctionId rx_alloc_func_id =
        module_.selected_function_name_to_function_id_.at("__rx_alloc");
    auto value_addr = emitCall(rx_alloc_func_id, {size, align});
    emitStore(value.operand_.value(), value_addr.value());
    return ExprResult{.terminated_ = false, .operand_ = value_addr.value()};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::Clone)
  {
    ExprResult receiver_result =
        generateExpr(call_expr->arguments_[0].get(), semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    FunctionId clone_func_id = getOrCreateCloneFunction(
        call_target.owner_type_id_.value(), semantic_ctx);
    auto cloned_value =
        emitCall(clone_func_id, {receiver_result.operand_.value()});
    return ExprResult{.terminated_ = false, .operand_ = cloned_value.value()};
  }
  throw std::logic_error("Builtin call expressions are not implemented");
}

ExprResult
IRGenerator::generateMethodCallExpr(const MethodCallExpr *method_call_expr,
                                    semantic::SemanticContext &semantic_ctx)
{
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(method_call_expr);
  const auto &call_target = expr_info.call_target_.value();
  if (call_target.kind_ == semantic::CallTargetKind::Function)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    std::vector<Operand> arguments;
    arguments.push_back(receiver_result.operand_.value());
    for (const auto &argument_expr : method_call_expr->arguments_)
    {
      ExprResult argument_result =
          generateExpr(argument_expr.get(), semantic_ctx);
      if (argument_result.terminated_)
      {
        return argument_result;
      }
      arguments.push_back(argument_result.operand_.value());
    }
    auto result =
        emitCall(call_target.function_id_.value(), std::move(arguments));
    if (result.has_value())
    {
      return ExprResult{.operand_ = result.value()};
    }
    return ExprResult{};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecLen)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_struct_addr = std::get<Value>(receiver_result.operand_.value());
    Value len = loadVecLen(vec_struct_addr, call_target.owner_type_id_.value(),
                           semantic_ctx);
    return ExprResult{.terminated_ = false, .operand_ = len};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecIsEmpty)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_struct_addr = std::get<Value>(receiver_result.operand_.value());
    Value len = loadVecLen(vec_struct_addr, call_target.owner_type_id_.value(),
                           semantic_ctx);
    Value is_empty =
        emitCompare(CompareOp::Equal, len,
                    IntegerConst{.value_ = 0, .type_id_ = len.type_id_});
    return ExprResult{.terminated_ = false, .operand_ = is_empty};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecPush)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_struct_addr = std::get<Value>(receiver_result.operand_.value());
    auto element_expr = method_call_expr->arguments_[0].get();
    auto element_result = generateExpr(element_expr, semantic_ctx);
    if (element_result.terminated_)
    {
      return element_result;
    }
    emitVecPush(vec_struct_addr, element_result.operand_.value(),
                call_target.owner_type_id_.value(), semantic_ctx);
    return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::VecRemove)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    Value vec_struct_addr = std::get<Value>(receiver_result.operand_.value());
    auto index_expr = method_call_expr->arguments_[0].get();
    auto index_result = generateExpr(index_expr, semantic_ctx);
    if (index_result.terminated_)
    {
      return index_result;
    }
    Value removed_value =
        emitVecRemove(vec_struct_addr, index_result.operand_.value(),
                      call_target.owner_type_id_.value(), semantic_ctx);
    return ExprResult{.terminated_ = false, .operand_ = removed_value};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::ArrayLen)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    const auto &array_type = static_cast<const semantic::ArraySemType &>(
        semantic_ctx.getType(call_target.owner_type_id_.value()));
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    return ExprResult{
        .terminated_ = false,
        .operand_ = IntegerConst{
            .value_ = static_cast<std::uint64_t>(array_type.length_),
            .type_id_ = int32_type_id}};
  }
  else if (call_target.kind_ == semantic::CallTargetKind::Clone)
  {
    ExprResult receiver_result =
        generateMethodReceiver(method_call_expr, semantic_ctx);
    if (receiver_result.terminated_)
    {
      return receiver_result;
    }
    FunctionId clone_func_id = getOrCreateCloneFunction(
        call_target.owner_type_id_.value(), semantic_ctx);
    auto cloned_value =
        emitCall(clone_func_id, {receiver_result.operand_.value()});
    return ExprResult{.terminated_ = false, .operand_ = cloned_value.value()};
  }
  throw std::logic_error("Builtin method call expressions are not implemented");
}

ExprResult
IRGenerator::generateMethodReceiver(const MethodCallExpr *method_call_expr,
                                    semantic::SemanticContext &semantic_ctx)
{
  const Expr *base = method_call_expr->base_.get();
  const auto &expr_info = semantic_ctx.expr_to_exprinfos_.at(method_call_expr);
  bool direct = expr_info.receiver_adjustment_.value() ==
                semantic::ReceiverAdjustmentKind::Direct;
  // 无需解引用
  if (expr_info.base_derefs_.empty())
  {
    if (direct)
    {
      return generateExpr(base, semantic_ctx);
    }
    return getPlaceAddress(base, semantic_ctx);
  }
  // 需要解引用
  ExprResult base_result = generateExpr(base, semantic_ctx);
  if (base_result.terminated_)
  {
    return base_result;
  }
  Value receiver_addr = std::get<Value>(base_result.operand_.value());
  IRTypeId ptr_type_id = module_.ir_type_table_.getOrCreatePointerType();
  // 基表达式的指针值已经是第一层解引用得到的地址
  for (std::size_t i = 1; i < expr_info.base_derefs_.size(); i++)
  {
    receiver_addr = emitLoad(ptr_type_id, receiver_addr);
  }
  // 如果最后需要调整为引用，直接少解引用一次
  if (!direct)
  {
    return ExprResult{.operand_ = receiver_addr};
  }
  // 最后需要传实例，则需最后一次load，需要调用者的type_id
  // 获取调用者的type_id
  semantic::TypeId receiver_type_id =
      semantic_ctx.expr_to_exprinfos_.at(base).type_id_;
  for (semantic::DerefKind deref_kind : expr_info.base_derefs_)
  {
    receiver_type_id =
        getDereferencedTypeId(receiver_type_id, deref_kind, semantic_ctx);
  }
  IRTypeId ir_receiver_type_id = lowerType(receiver_type_id, semantic_ctx);
  return ExprResult{.operand_ = emitLoad(ir_receiver_type_id, receiver_addr)};
}

IRGenerator::TypeLayout IRGenerator::getTypeLayout(IRTypeId ir_type_id)
{
  auto it = ir_type_id_to_type_layout_.find(ir_type_id);
  if (it != ir_type_id_to_type_layout_.end())
  {
    return it->second;
  }
  IRGenerator::TypeLayout type_layout;
  IRType ir_type = module_.ir_type_table_.getType(ir_type_id);
  if (auto ir_struct_type = std::get_if<StructIRType>(&ir_type))
  {
    StructId struct_id = ir_struct_type->struct_id_;
    std::vector<IRTypeId> struct_field_type_id_;
    struct_field_type_id_ = module_.structs_.find(struct_id)->second.types_;
    for (auto field_ir_type_id : struct_field_type_id_)
    {
      auto field_type_layout = getTypeLayout(field_ir_type_id);
      type_layout.size_ = (type_layout.size_ + field_type_layout.align_ - 1) /
                          field_type_layout.align_ * field_type_layout.align_;
      type_layout.size_ += field_type_layout.size_;
      type_layout.align_ =
          std::max(type_layout.align_, field_type_layout.align_);
    }
    type_layout.size_ = (type_layout.size_ + type_layout.align_ - 1) /
                        type_layout.align_ * type_layout.align_;
  }
  else if (auto ir_array_type = std::get_if<ArrayIRType>(&ir_type))
  {
    auto element_type_id = ir_array_type->element_type_id_;
    auto element_type_layout = getTypeLayout(element_type_id);
    type_layout.align_ = element_type_layout.align_;
    type_layout.size_ = element_type_layout.size_ * ir_array_type->length_;
  }
  else if (auto ir_void_type = std::get_if<VoidIRType>(&ir_type))
  {
    type_layout.align_ = 1;
    type_layout.size_ = 0;
  }
  else if (auto ir_int_type = std::get_if<IntegerIRType>(&ir_type))
  {
    type_layout.align_ = (ir_int_type->bit_width_ + 7) / 8;
    type_layout.size_ = (ir_int_type->bit_width_ + 7) / 8;
  }
  else // pointer type
  {
    type_layout.align_ = 4;
    type_layout.size_ = 4;
  }
  ir_type_id_to_type_layout_.emplace(ir_type_id, type_layout);
  return type_layout;
}

Value IRGenerator::loadVecLen(Value vec_addr, semantic::TypeId vec_type_id,
                              semantic::SemanticContext &semantic_ctx)
{
  IRTypeId ir_vec_type_id = lowerType(vec_type_id, semantic_ctx);
  IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  Value len_addr =
      emitGetElementPtr(ir_vec_type_id, vec_addr,
                        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
                         IntegerConst{.value_ = 1, .type_id_ = int32_type_id}});
  return emitLoad(int32_type_id, len_addr);
}

Value IRGenerator::loadVecCapacity(Value vec_addr, semantic::TypeId vec_type_id,
                                   semantic::SemanticContext &semantic_ctx)
{
  IRTypeId ir_vec_type_id = lowerType(vec_type_id, semantic_ctx);
  IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  Value len_addr =
      emitGetElementPtr(ir_vec_type_id, vec_addr,
                        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
                         IntegerConst{.value_ = 2, .type_id_ = int32_type_id}});
  return emitLoad(int32_type_id, len_addr);
}

void IRGenerator::emitVecPush(Value vec_addr, Operand element_operand,
                              semantic::TypeId vec_type_id,
                              semantic::SemanticContext &semantic_ctx)
{
  // 算stride, align
  IRTypeId element_ir_type_id = getOperandTypeId(element_operand);
  TypeLayout element_type_layout = getTypeLayout(element_ir_type_id);
  IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  IntegerConst stride{.value_ = element_type_layout.size_,
                      .type_id_ = int32_type_id};
  IntegerConst align{.value_ = element_type_layout.align_,
                     .type_id_ = int32_type_id};
  // 算new_capacity
  Value vec_capacity = loadVecCapacity(vec_addr, vec_type_id, semantic_ctx);
  Value doubled_capacity = emitBinary(
      BinaryOp::Mul, IntegerConst{.value_ = 2, .type_id_ = int32_type_id},
      vec_capacity);
  Value new_capacity =
      emitBinary(BinaryOp::Add, doubled_capacity,
                 IntegerConst{.value_ = 1, .type_id_ = int32_type_id});
  // 给element分配空间
  Value element_addr = emitAlloca(element_ir_type_id);
  emitStore(element_operand, element_addr);
  FunctionId push_id =
      module_.selected_function_name_to_function_id_.at("rx_vec_push");
  emitCall(push_id, {vec_addr, element_addr, stride, align, new_capacity});
}

Value IRGenerator::emitVecRemove(Value vec_addr, Operand index_operand,
                                 semantic::TypeId vec_type_id,
                                 semantic::SemanticContext &semantic_ctx)
{
  const auto &vec_type = static_cast<const semantic::VecSemType &>(
      semantic_ctx.getType(vec_type_id));
  IRTypeId element_ir_type_id =
      lowerType(vec_type.element_type_id_, semantic_ctx);
  TypeLayout element_type_layout = getTypeLayout(element_ir_type_id);
  IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
  IntegerConst stride{.value_ = element_type_layout.size_,
                      .type_id_ = int32_type_id};
  Value result_addr = emitAlloca(element_ir_type_id);
  FunctionId remove_id =
      module_.selected_function_name_to_function_id_.at("rx_vec_remove");
  emitCall(remove_id, {vec_addr, index_operand, result_addr, stride});
  return emitLoad(element_ir_type_id, result_addr);
}

FunctionId
IRGenerator::getOrCreateCloneFunction(semantic::TypeId type_id,
                                      semantic::SemanticContext &semantic_ctx)
{
  if (dynamic_cast<const semantic::IntegerSemType *>(
          &semantic_ctx.getType(type_id)))
  {
    // 所有整数类型共用同一个克隆函数
    type_id = semantic_ctx.getBuiltinTypeId("i32").value();
  }
  auto it = clone_func_ids_.find(type_id);
  if (it != clone_func_ids_.end())
  {
    return it->second;
  }
  // 登记声明
  FunctionId clone_func_id = next_runtime_func_id;
  next_runtime_func_id++;
  IRTypeId ptr_type_id = module_.ir_type_table_.getOrCreatePointerType();
  IRTypeId target_ir_type_id = lowerType(type_id, semantic_ctx);
  Value src_ptr = newValue(ptr_type_id);
  Function clone_func{.func_id_ = clone_func_id,
                      .return_type_id_ = target_ir_type_id,
                      .arg_values_ = {src_ptr}};
  module_.functions_.emplace(clone_func_id, clone_func);
  clone_func_ids_.emplace(type_id, clone_func_id);
  // 保存当前光标
  auto saved_func_id = current_function_id_;
  auto saved_block_id = current_block_id_;
  auto saved_block_index = current_block_index_;
  // 切换到clone函数
  current_function_id_ = clone_func_id;
  BlockId entry_block_id = newBlock();
  setInsertPoint(entry_block_id);
  // 按语义类型分发生成克隆函数体（各分支只调用 emitReturn，不要提前 return）
  const semantic::SemType &sem_type = semantic_ctx.getType(type_id);
  if (dynamic_cast<const semantic::IntegerSemType *>(&sem_type) ||
      dynamic_cast<const semantic::BoolSemType *>(&sem_type) ||
      dynamic_cast<const semantic::ReferenceSemType *>(&sem_type))
  {
    Value cloned_value = emitLoad(target_ir_type_id, src_ptr);
    emitReturn(cloned_value);
  }
  else if (const auto *struct_type =
               dynamic_cast<const semantic::StructSemType *>(&sem_type))
  {
    Value new_struct_ptr = emitAlloca(target_ir_type_id);
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    const auto &members =
        semantic_ctx.structs_[struct_type->struct_id_].members_;
    for (std::size_t i = 0; i < members.size(); i++)
    {
      Value src_field_ptr = emitGetElementPtr(
          target_ir_type_id, src_ptr,
          {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
           IntegerConst{.value_ = i, .type_id_ = int32_type_id}});
      FunctionId field_clone_id =
          getOrCreateCloneFunction(members[i].type_id_, semantic_ctx);
      Value cloned_field = emitCall(field_clone_id, {src_field_ptr}).value();
      Value new_struct_field_ptr = emitGetElementPtr(
          target_ir_type_id, new_struct_ptr,
          {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
           IntegerConst{.value_ = i, .type_id_ = int32_type_id}});
      emitStore(cloned_field, new_struct_field_ptr);
    }
    emitReturn(emitLoad(target_ir_type_id, new_struct_ptr));
  }
  else if (const auto *box_type =
               dynamic_cast<const semantic::BoxSemType *>(&sem_type))
  {
    // 分配新的堆上空间
    IRTypeId elem_ir_type_id =
        lowerType(box_type->element_type_id_, semantic_ctx);
    TypeLayout elem_layout = getTypeLayout(elem_ir_type_id);
    Value old_elem_ptr = emitLoad(ptr_type_id, src_ptr);
    FunctionId rx_alloc_func_id =
        module_.selected_function_name_to_function_id_.at("__rx_alloc");
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    IntegerConst size{.value_ = elem_layout.size_, .type_id_ = int32_type_id};
    IntegerConst align{.value_ = elem_layout.align_, .type_id_ = int32_type_id};
    Value new_elem_ptr = emitCall(rx_alloc_func_id, {size, align}).value();
    // 调用T的clone函数
    FunctionId elem_clone_func_id =
        getOrCreateCloneFunction(box_type->element_type_id_, semantic_ctx);
    Value cloned_elem = emitCall(elem_clone_func_id, {old_elem_ptr}).value();
    emitStore(cloned_elem, new_elem_ptr);
    emitReturn(new_elem_ptr);
  }
  else if (const auto *array_type =
               dynamic_cast<const semantic::ArraySemType *>(&sem_type))
  {
    Value new_array_ptr = emitAlloca(target_ir_type_id);
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    Value index_ptr = emitAlloca(int32_type_id);
    emitStore(IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index_ptr);
    FunctionId elem_clone_func_id =
        getOrCreateCloneFunction(array_type->element_type_id_, semantic_ctx);
    BlockId cond_block_id = newBlock();
    BlockId body_block_id = newBlock();
    BlockId done_block_id = newBlock();
    emitJump(cond_block_id);
    // 条件块
    setInsertPoint(cond_block_id);
    Value index = emitLoad(int32_type_id, index_ptr);
    Value cond = emitCompare(
        CompareOp::UnsignedLess, index,
        IntegerConst{.value_ = static_cast<std::uint64_t>(array_type->length_),
                     .type_id_ = int32_type_id});
    emitBranch(cond, body_block_id, done_block_id);
    // body块
    setInsertPoint(body_block_id);
    Value src_elem_ptr = emitGetElementPtr(
        target_ir_type_id, src_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index});
    Value cloned_elem = emitCall(elem_clone_func_id, {src_elem_ptr}).value();
    Value dst_elem_ptr = emitGetElementPtr(
        target_ir_type_id, new_array_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index});
    emitStore(cloned_elem, dst_elem_ptr);
    Value next_index =
        emitBinary(BinaryOp::Add, index,
                   IntegerConst{.value_ = 1, .type_id_ = int32_type_id});
    emitStore(next_index, index_ptr);
    emitJump(cond_block_id);
    // out块
    setInsertPoint(done_block_id);
    emitReturn(emitLoad(target_ir_type_id, new_array_ptr));
  }
  else if (const auto *vec_type =
               dynamic_cast<const semantic::VecSemType *>(&sem_type))
  {
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    Value new_vec_ptr = emitAlloca(target_ir_type_id);
    Value src_data_field = emitGetElementPtr(
        target_ir_type_id, src_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 0, .type_id_ = int32_type_id}});
    Value src_data = emitLoad(ptr_type_id, src_data_field);
    Value len = loadVecLen(src_ptr, type_id, semantic_ctx);
    // 新Vec的len和cap均设为len
    Value new_len_field = emitGetElementPtr(
        target_ir_type_id, new_vec_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 1, .type_id_ = int32_type_id}});
    emitStore(len, new_len_field);
    Value new_cap_field = emitGetElementPtr(
        target_ir_type_id, new_vec_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 2, .type_id_ = int32_type_id}});
    emitStore(len, new_cap_field);
    Value is_empty = emitCompare(
        CompareOp::Equal, len,
        IntegerConst{.value_ = 0, .type_id_ = int32_type_id});
    BlockId empty_ret_block_id = newBlock();
    BlockId non_empty_block_id = newBlock();
    BlockId cond_block_id = newBlock();
    BlockId body_block_id = newBlock();
    BlockId out_block_id = newBlock();
    emitBranch(is_empty, empty_ret_block_id, non_empty_block_id);
    // 空 Vec: {null, 0, 0}
    setInsertPoint(empty_ret_block_id);
    Value empty_data_field = emitGetElementPtr(
        target_ir_type_id, new_vec_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 0, .type_id_ = int32_type_id}});
    emitStore(PtrConst{.type_id_ = ptr_type_id}, empty_data_field);
    emitReturn(emitLoad(target_ir_type_id, new_vec_ptr));
    // non_empty：一次性分配 len * stride 字节的新堆缓冲区，并初始化index
    setInsertPoint(non_empty_block_id);
    IRTypeId elem_ir_type_id =
        lowerType(vec_type->element_type_id_, semantic_ctx);
    TypeLayout elem_layout = getTypeLayout(elem_ir_type_id);
    Value total_bytes = emitBinary(
        BinaryOp::Mul, len,
        IntegerConst{.value_ = elem_layout.size_, .type_id_ = int32_type_id});
    FunctionId rx_alloc_func_id =
        module_.selected_function_name_to_function_id_.at("__rx_alloc");
    Value new_data = emitCall(
        rx_alloc_func_id,
        {total_bytes,
         IntegerConst{.value_ = elem_layout.align_, .type_id_ = int32_type_id}})
        .value();
    Value new_data_field = emitGetElementPtr(
        target_ir_type_id, new_vec_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 0, .type_id_ = int32_type_id}});
    emitStore(new_data, new_data_field);
    Value index_ptr = emitAlloca(int32_type_id);
    emitStore(IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index_ptr);
    FunctionId elem_clone_func_id =
        getOrCreateCloneFunction(vec_type->element_type_id_, semantic_ctx);
    emitJump(cond_block_id);
    // while cond：index < len
    setInsertPoint(cond_block_id);
    Value index = emitLoad(int32_type_id, index_ptr);
    Value cond = emitCompare(CompareOp::UnsignedLess, index, len);
    emitBranch(cond, body_block_id, out_block_id);
    // body块：clone第 index 个元素并写入 new_data[index]
    setInsertPoint(body_block_id);
    Value src_elem_ptr = emitGetElementPtr(elem_ir_type_id, src_data, {index});
    Value cloned_elem = emitCall(elem_clone_func_id, {src_elem_ptr}).value();
    Value dst_elem_ptr = emitGetElementPtr(elem_ir_type_id, new_data, {index});
    emitStore(cloned_elem, dst_elem_ptr);
    Value next_index = emitBinary(
        BinaryOp::Add, index,
        IntegerConst{.value_ = 1, .type_id_ = int32_type_id});
    emitStore(next_index, index_ptr);
    emitJump(cond_block_id);
    // out块：load 出新 Vec 并返回
    setInsertPoint(out_block_id);
    emitReturn(emitLoad(target_ir_type_id, new_vec_ptr));
  }
  // 恢复外层光标
  current_function_id_ = saved_func_id;
  current_block_id_ = saved_block_id;
  current_block_index_ = saved_block_index;
  return clone_func_id;
}

FunctionId
IRGenerator::getOrCreateEqFunction(semantic::TypeId type_id,
                                   semantic::SemanticContext &semantic_ctx)
{
  if (dynamic_cast<const semantic::IntegerSemType *>(
          &semantic_ctx.getType(type_id)))
  {
    // 所有整数类型共用同一个相等比较函数
    type_id = semantic_ctx.getBuiltinTypeId("i32").value();
  }
  auto it = eq_func_ids_.find(type_id);
  if (it != eq_func_ids_.end())
  {
    return it->second;
  }
  // 先登记声明
  FunctionId eq_func_id = next_runtime_func_id;
  next_runtime_func_id++;
  IRTypeId ptr_type_id = module_.ir_type_table_.getOrCreatePointerType();
  IRTypeId bool_type_id = module_.ir_type_table_.getOrCreateIntegerType(1);
  IRTypeId target_ir_type_id = lowerType(type_id, semantic_ctx);
  Value lhs_ptr = newValue(ptr_type_id);
  Value rhs_ptr = newValue(ptr_type_id);
  Function eq_func{.func_id_ = eq_func_id,
                   .return_type_id_ = bool_type_id,
                   .arg_values_ = {lhs_ptr, rhs_ptr}};
  module_.functions_.emplace(eq_func_id, eq_func);
  eq_func_ids_.emplace(type_id, eq_func_id);
  // 保存外层光标
  auto saved_func_id = current_function_id_;
  auto saved_block_id = current_block_id_;
  auto saved_block_index = current_block_index_;
  // 切换到相等比较函数
  current_function_id_ = eq_func_id;
  BlockId entry_block_id = newBlock();
  setInsertPoint(entry_block_id);
  // 分发
  const semantic::SemType &sem_type = semantic_ctx.getType(type_id);
  if (dynamic_cast<const semantic::IntegerSemType *>(&sem_type) ||
      dynamic_cast<const semantic::BoolSemType *>(&sem_type))
  {
    Value lhs_val = emitLoad(target_ir_type_id, lhs_ptr);
    Value rhs_val = emitLoad(target_ir_type_id, rhs_ptr);
    Value eq_result = emitCompare(CompareOp::Equal, lhs_val, rhs_val);
    emitReturn(eq_result);
  }
  else if (const auto *ref_type =
               dynamic_cast<const semantic::ReferenceSemType *>(&sem_type))
  {
    Value lhs_inner_ptr = emitLoad(ptr_type_id, lhs_ptr);
    Value rhs_inner_ptr = emitLoad(ptr_type_id, rhs_ptr);
    FunctionId inner_eq_id =
        getOrCreateEqFunction(ref_type->inner_type_id_, semantic_ctx);
    emitReturn(emitCall(inner_eq_id, {lhs_inner_ptr, rhs_inner_ptr}).value());
  }
  else if (const auto *box_type =
               dynamic_cast<const semantic::BoxSemType *>(&sem_type))
  {
    Value lhs_elem_ptr = emitLoad(ptr_type_id, lhs_ptr);
    Value rhs_elem_ptr = emitLoad(ptr_type_id, rhs_ptr);
    FunctionId elem_eq_id =
        getOrCreateEqFunction(box_type->element_type_id_, semantic_ctx);
    emitReturn(emitCall(elem_eq_id, {lhs_elem_ptr, rhs_elem_ptr}).value());
  }
  else if (const auto *struct_type =
               dynamic_cast<const semantic::StructSemType *>(&sem_type))
  {
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    const auto &members =
        semantic_ctx.structs_[struct_type->struct_id_].members_;
    BlockId false_block_id = newBlock();
    for (std::size_t i = 0; i < members.size(); i++)
    {
      Value lhs_field_ptr = emitGetElementPtr(
          target_ir_type_id, lhs_ptr,
          {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
           IntegerConst{.value_ = i, .type_id_ = int32_type_id}});
      Value rhs_field_ptr = emitGetElementPtr(
          target_ir_type_id, rhs_ptr,
          {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
           IntegerConst{.value_ = i, .type_id_ = int32_type_id}});
      FunctionId field_eq_id =
          getOrCreateEqFunction(members[i].type_id_, semantic_ctx);
      Value field_eq =
          emitCall(field_eq_id, {lhs_field_ptr, rhs_field_ptr}).value();
      BlockId next_block_id = newBlock();
      emitBranch(field_eq, next_block_id, false_block_id);
      setInsertPoint(next_block_id);
    }
    // 最后一个块返回true
    emitReturn(IntegerConst{.value_ = 1, .type_id_ = bool_type_id});
    // false block
    setInsertPoint(false_block_id);
    emitReturn(IntegerConst{.value_ = 0, .type_id_ = bool_type_id});
  }
  else if (const auto *array_type =
               dynamic_cast<const semantic::ArraySemType *>(&sem_type))
  {
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    // 分配index_addr
    Value index_ptr = emitAlloca(int32_type_id);
    emitStore(IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index_ptr);
    FunctionId elem_eq_id =
        getOrCreateEqFunction(array_type->element_type_id_, semantic_ctx);
    BlockId cond_block_id = newBlock();
    BlockId body_block_id = newBlock();
    BlockId true_block_id = newBlock();
    BlockId false_block_id = newBlock();
    emitJump(cond_block_id);
    // cond块
    setInsertPoint(cond_block_id);
    Value index = emitLoad(int32_type_id, index_ptr);
    Value cond = emitCompare(
        CompareOp::UnsignedLess, index,
        IntegerConst{.value_ = static_cast<std::uint64_t>(array_type->length_),
                     .type_id_ = int32_type_id});
    emitBranch(cond, body_block_id, true_block_id);
    // body块
    setInsertPoint(body_block_id);
    Value lhs_elem_ptr = emitGetElementPtr(
        target_ir_type_id, lhs_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index});
    Value rhs_elem_ptr = emitGetElementPtr(
        target_ir_type_id, rhs_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index});
    Value next_index = emitBinary(
        BinaryOp::Add, index,
        IntegerConst{.value_ = 1, .type_id_ = int32_type_id});// index++
    emitStore(next_index, index_ptr);
    Value elem_eq =
        emitCall(elem_eq_id, {lhs_elem_ptr, rhs_elem_ptr}).value();
    emitBranch(elem_eq, cond_block_id, false_block_id);
    // true块
    setInsertPoint(true_block_id);
    emitReturn(IntegerConst{.value_ = 1, .type_id_ = bool_type_id});
    // false块
    setInsertPoint(false_block_id);
    emitReturn(IntegerConst{.value_ = 0, .type_id_ = bool_type_id});
  }
  else if (const auto *vec_type =
               dynamic_cast<const semantic::VecSemType *>(&sem_type))
  {
    IRTypeId int32_type_id = module_.ir_type_table_.getOrCreateIntegerType(32);
    // len_cond块，要初始化index, load出data
    Value index_ptr = emitAlloca(int32_type_id);
    emitStore(IntegerConst{.value_ = 0, .type_id_ = int32_type_id}, index_ptr);
    Value lhs_data_field = emitGetElementPtr(
        target_ir_type_id, lhs_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 0, .type_id_ = int32_type_id}});
    Value lhs_data = emitLoad(ptr_type_id, lhs_data_field);
    Value rhs_data_field = emitGetElementPtr(
        target_ir_type_id, rhs_ptr,
        {IntegerConst{.value_ = 0, .type_id_ = int32_type_id},
         IntegerConst{.value_ = 0, .type_id_ = int32_type_id}});
    Value rhs_data = emitLoad(ptr_type_id, rhs_data_field);
    Value lhs_len = loadVecLen(lhs_ptr, type_id, semantic_ctx);
    Value rhs_len = loadVecLen(rhs_ptr, type_id, semantic_ctx);
    IRTypeId elem_ir_type_id =
        lowerType(vec_type->element_type_id_, semantic_ctx);
    FunctionId elem_eq_id =
        getOrCreateEqFunction(vec_type->element_type_id_, semantic_ctx);
    Value len_eq = emitCompare(CompareOp::Equal, lhs_len, rhs_len);

    BlockId cond_block_id = newBlock();
    BlockId body_block_id = newBlock();
    BlockId true_block_id = newBlock();
    BlockId false_block_id = newBlock();
    emitBranch(len_eq, cond_block_id, false_block_id);
    // cond 块：index < lhs_len
    setInsertPoint(cond_block_id);
    Value index = emitLoad(int32_type_id, index_ptr);
    Value cond = emitCompare(CompareOp::UnsignedLess, index, lhs_len);
    emitBranch(cond, body_block_id, true_block_id);
    // body 块：GEP 算元素地址、index++，eq元素
    setInsertPoint(body_block_id);
    Value lhs_elem_ptr = emitGetElementPtr(elem_ir_type_id, lhs_data, {index});
    Value rhs_elem_ptr = emitGetElementPtr(elem_ir_type_id, rhs_data, {index});
    Value next_index = emitBinary(
        BinaryOp::Add, index,
        IntegerConst{.value_ = 1, .type_id_ = int32_type_id});
    emitStore(next_index, index_ptr);
    Value elem_eq =
        emitCall(elem_eq_id, {lhs_elem_ptr, rhs_elem_ptr}).value();
    emitBranch(elem_eq, cond_block_id, false_block_id);
    // true 块
    setInsertPoint(true_block_id);
    emitReturn(IntegerConst{.value_ = 1, .type_id_ = bool_type_id});
    // false 块
    setInsertPoint(false_block_id);
    emitReturn(IntegerConst{.value_ = 0, .type_id_ = bool_type_id});
  }
  // 恢复外层光标
  current_function_id_ = saved_func_id;
  current_block_id_ = saved_block_id;
  current_block_index_ = saved_block_index;
  return eq_func_id;
}

Operand IRGenerator::generateEquality(semantic::TypeId type_id,
                                      Operand lhs_operand, Operand rhs_operand,
                                      semantic::SemanticContext &semantic_ctx)
{
  IRTypeId value_ir_type_id = lowerType(type_id, semantic_ctx);
  Value lhs_ptr = emitAlloca(value_ir_type_id);
  emitStore(lhs_operand, lhs_ptr);
  Value rhs_ptr = emitAlloca(value_ir_type_id);
  emitStore(rhs_operand, rhs_ptr);
  FunctionId eq_func_id = getOrCreateEqFunction(type_id, semantic_ctx);
  return emitCall(eq_func_id, {lhs_ptr, rhs_ptr}).value();
}

semantic::TypeId
IRGenerator::getDereferencedTypeId(semantic::TypeId type_id,
                                   semantic::DerefKind deref_kind,
                                   semantic::SemanticContext &semantic_ctx)
{
  const auto &type = semantic_ctx.getType(type_id);
  if (deref_kind == semantic::DerefKind::Reference)
  {
    return dynamic_cast<const semantic::ReferenceSemType *>(&type)
        ->inner_type_id_;
  }
  return dynamic_cast<const semantic::BoxSemType *>(&type)->element_type_id_;
}

Operand IRGenerator::applyCoercion(Operand operand,
                                   const semantic::ExprInfo &expr_info)
{
  for (std::size_t i = 0; i + 1 < expr_info.coercion_derefs_.size(); i++)
  {
    // 最后一步解引用不执行
    auto ptr = std::get_if<Value>(&operand);
    operand = emitLoad(module_.ir_type_table_.getOrCreatePointerType(), *ptr);
  }
  return operand;
}

ExprResult IRGenerator::generateLetStmt(const LetStmt *let_stmt,
                                        semantic::SemanticContext &semantic_ctx)
{
  ExprResult initial_result = generateExpr(let_stmt->expr_.get(), semantic_ctx);
  if (initial_result.terminated_)
  {
    return initial_result;
  }
  semantic::LocalId local_id = semantic_ctx.let_to_local_ids_.at(let_stmt);
  createLocal(local_id, initial_result.operand_.value());
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

ExprResult
IRGenerator::generateBlockExpr(const BlockExpr *block_expr,
                               semantic::SemanticContext &semantic_ctx)
{
  const Expr *tail_expr = block_expr->tail_expr_.get();
  std::size_t stmt_count = block_expr->stmts_.size();
  // 确定尾表达式
  if (!tail_expr && stmt_count > 0)
  {
    const auto *last_stmt = dynamic_cast<const ExprStmt *>(
        block_expr->stmts_[stmt_count - 1].get());
    if (last_stmt && !last_stmt->has_semicolon_)
    {
      tail_expr = last_stmt->expr_.get();
      stmt_count--;
    }
  }
  for (std::size_t i = 0; i < stmt_count; i++)
  {
    const Stmt *stmt = block_expr->stmts_[i].get();
    ExprResult result;
    if (const auto *let_stmt = dynamic_cast<const LetStmt *>(stmt))
    {
      result = generateLetStmt(let_stmt, semantic_ctx);
    }
    else
    {
      const auto *expr_stmt = dynamic_cast<const ExprStmt *>(stmt);
      result = generateExpr(expr_stmt->expr_.get(), semantic_ctx);
    }
    // 终止则返回
    if (result.terminated_)
    {
      return ExprResult{.terminated_ = true, .operand_ = std::nullopt};
    }
  }
  if (tail_expr)
  {
    return generateExpr(tail_expr, semantic_ctx);
  }
  return ExprResult{.terminated_ = false, .operand_ = std::nullopt};
}

void IRGenerator::generateFunctionBody(semantic::SemanticContext &semantic_ctx)
{
  for (FunctionId now_function_id = 0;
       now_function_id < semantic_ctx.functions_.size(); now_function_id++)
  {
    auto &now_function = module_.functions_.find(now_function_id)->second;
    const auto &func_info = semantic_ctx.functions_[now_function_id];
    if (func_info.is_builtin_) // 跳过内置函数
    {
      continue;
    }
    current_function_id_ = now_function_id;
    localid_to_place_.clear();
    current_block_id_ = std::nullopt;
    current_block_index_ = std::nullopt;
    BlockId now_block_id = newBlock();
    setInsertPoint(now_block_id);
    // 处理参数变量初始化
    const auto &local_ids =
        semantic_ctx.function_id_to_func_local_ids_.at(now_function_id);
    for (std::size_t i = 0; i < now_function.arg_values_.size(); i++)
    {
      auto arg_value = now_function.arg_values_[i];
      semantic::LocalId local_id = local_ids.param_local_ids_[i];
      createLocal(local_id, arg_value);
    }
    // 生成函数体blockExpr
    const FuncItem *func_item = func_info.declaration_;
    auto expr_result =
        generateBlockExpr(func_item->block_expr_.get(), semantic_ctx);
    if (!expr_result.terminated_) // 正常结束，补生成返回指令
    {
      emitReturn(expr_result.operand_);
    }
  }
}

void IRGenerator::createLocal(semantic::LocalId local_id,
                              Operand initial_operand)
{
  Value place = emitAlloca(getOperandTypeId(initial_operand));
  emitStore(initial_operand, place);
  localid_to_place_.emplace(local_id, place);
}

Value IRGenerator::emitAlloca(IRTypeId type_id)
{
  AllocaInst alloca_inst;
  alloca_inst.type_id_ = type_id;
  alloca_inst.return_ptr_ =
      newValue(module_.ir_type_table_.getOrCreatePointerType());
  emit(alloca_inst);
  return alloca_inst.return_ptr_;
}
Value IRGenerator::emitLoad(IRTypeId type_id, Value ptr)
{
  LoadInst load_inst;
  load_inst.type_id_ = type_id;
  load_inst.ptr_ = ptr;
  load_inst.return_value_ = newValue(type_id);
  emit(load_inst);
  return load_inst.return_value_;
}
void IRGenerator::emitStore(Operand operand, Value ptr)
{
  StoreInst store_inst;
  store_inst.operand_ = operand;
  store_inst.ptr_ = ptr;
  store_inst.type_id_ = getOperandTypeId(operand);
  emit(store_inst);
}
Value IRGenerator::emitBinary(BinaryOp op, Operand lhs_operand,
                              Operand rhs_operand)
{
  IRTypeId type_id = getOperandTypeId(lhs_operand);
  Value result = newValue(type_id);
  emit(BinaryInst{.return_value_ = result,
                  .op_ = op,
                  .type_id_ = type_id,
                  .lhs_operand_ = lhs_operand,
                  .rhs_operand_ = rhs_operand});
  return result;
}

Value IRGenerator::emitCompare(CompareOp op, Operand lhs_operand,
                               Operand rhs_operand)
{
  Value result = newValue(module_.ir_type_table_.getOrCreateIntegerType(1));
  emit(CompareInst{.return_value_ = result,
                   .op_ = op,
                   .type_id_ = getOperandTypeId(lhs_operand),
                   .lhs_operand_ = lhs_operand,
                   .rhs_operand_ = rhs_operand});
  return result;
}

Value IRGenerator::emitCast(CastOp op, Operand operand, IRTypeId to_type_id)
{
  Value result = newValue(to_type_id);
  emit(CastInst{.return_value_ = result,
                .op_ = op,
                .from_type_id_ = getOperandTypeId(operand),
                .from_operand_ = operand,
                .to_type_id_ = to_type_id});
  return result;
}

std::optional<Value> IRGenerator::emitCall(FunctionId func_id,
                                           std::vector<Operand> arguments)
{
  IRTypeId return_type_id = module_.functions_.at(func_id).return_type_id_;
  IRType return_type = module_.ir_type_table_.getType(return_type_id);
  std::optional<Value> result = std::nullopt;
  if (!std::holds_alternative<VoidIRType>(return_type))
  {
    result = newValue(return_type_id);
  }
  emit(CallInst{.return_value_ = result,
                .return_type_id_ = return_type_id,
                .func_id_ = func_id,
                .arg_operands_ = std::move(arguments)});
  return result;
}

Value IRGenerator::emitGetElementPtr(IRTypeId type_id, Value ptr,
                                     std::vector<Operand> indices)
{
  Value result = newValue(module_.ir_type_table_.getOrCreatePointerType());
  emit(GetElementPtrInst{.return_ptr_ = result,
                         .type_id_ = type_id,
                         .ptr_ = ptr,
                         .indexs_ = std::move(indices)});
  return result;
}

Value IRGenerator::emitPhi(IRTypeId type_id, std::vector<PhiIncoming> incomings)
{
  Value result = newValue(type_id);
  emit(PhiInst{.return_value_ = result, .incomings_ = std::move(incomings)});
  return result;
}

void IRGenerator::emitJump(BlockId target_block_id)
{
  JumpInst jump_inst;
  jump_inst.target_block_id_ = target_block_id;
  emit(jump_inst);
}

void IRGenerator::emitBranch(Operand condition, BlockId true_block_id,
                             BlockId false_block_id)
{
  emit(BranchInst{.cond_operand_ = condition,
                  .true_block_id_ = true_block_id,
                  .false_block_id_ = false_block_id});
}

void IRGenerator::emitReturn(std::optional<Operand> operand)
{
  emit(ReturnInst{.return_operand_ = std::move(operand)});
}

} // namespace ir
