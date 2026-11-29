#pragma once

#include "../semantic/SemanticContext.h"
#include "IRSymbol.h"
#include "IRTypeTable.h"
#include "Type.h"
#include <optional>
#include <unordered_map>
#include <vector>

namespace ir
{

class IRGenerator
{
public:
  Module generateIR(semantic::SemanticContext &semantic_ctx);
  IRGenerator(const Crate *crate) : crate_(crate) {}

private:
  struct LoopContext
  {
    BlockId continue_block_id_;
    // while 直接创建out，loop 在首次生成不终止 break 时创建loop_out
    std::optional<BlockId> break_block_id_ = std::nullopt;
    // 只记录不终止的的 break
    std::vector<PhiIncoming> break_incomings_;
  };

  struct TypeLayout
  {
    std::size_t size_ = 0;
    std::size_t align_ = 1;
  };

  // 约定若终止operand为空
  ExprResult generateExpr(const Expr *expr,
                          semantic::SemanticContext &semantic_ctx);
  // 返回位置地址；值表达式会临时物化，终止时 operand 为空
  ExprResult getPlaceAddress(const Expr *expr,
                           semantic::SemanticContext &semantic_ctx);
  ExprResult generateLiteralExpr(const LiteralExpr *literal_expr,
                                 semantic::SemanticContext &semantic_ctx);
  ExprResult generateUnitExpr(const UnitExpr *unit_expr,
                              semantic::SemanticContext &semantic_ctx);
  ExprResult generatePathExpr(const PathExpr *path_expr,
                              semantic::SemanticContext &semantic_ctx);
  ExprResult generateArrayExpr(const ArrayExpr *array_expr,
                               semantic::SemanticContext &semantic_ctx);
  ExprResult generateStructExpr(const StructExpr *struct_expr,
                                semantic::SemanticContext &semantic_ctx);
  ExprResult generateIfExpr(const IfExpr *if_expr,
                            semantic::SemanticContext &semantic_ctx);
  ExprResult generateLoopExpr(const LoopExpr *loop_expr,
                              semantic::SemanticContext &semantic_ctx);
  ExprResult generateWhileExpr(const WhileExpr *while_expr,
                               semantic::SemanticContext &semantic_ctx);
  ExprResult generateBreakExpr(const BreakExpr *break_expr,
                               semantic::SemanticContext &semantic_ctx);
  ExprResult generateReturnExpr(const ReturnExpr *return_expr,
                                semantic::SemanticContext &semantic_ctx);
  ExprResult generateContinueExpr(const ContinueExpr *continue_expr,
                                  semantic::SemanticContext &semantic_ctx);
  ExprResult generateUnaryExpr(const UnaryExpr *unary_expr,
                               semantic::SemanticContext &semantic_ctx);
  ExprResult generateBinaryExpr(const BinaryExpr *binary_expr,
                                semantic::SemanticContext &semantic_ctx);
  ExprResult generateArithmeticExpr(const BinaryExpr *binary_expr,
                                    semantic::SemanticContext &semantic_ctx);
  ExprResult generateBitwiseExpr(const BinaryExpr *binary_expr,
                                 semantic::SemanticContext &semantic_ctx);
  ExprResult generateShiftExpr(const BinaryExpr *binary_expr,
                               semantic::SemanticContext &semantic_ctx);
  ExprResult generateLogicalExpr(const BinaryExpr *binary_expr,
                                 semantic::SemanticContext &semantic_ctx);
  ExprResult generateEqualityExpr(const BinaryExpr *binary_expr,
                                  semantic::SemanticContext &semantic_ctx);
  ExprResult generateOrderingExpr(const BinaryExpr *binary_expr,
                                  semantic::SemanticContext &semantic_ctx);
  // 比较同一语义类型的两个值，返回 i1
  Operand generateEquality(semantic::TypeId type_id, Operand lhs_operand,
                            Operand rhs_operand,
                            semantic::SemanticContext &semantic_ctx);
  ExprResult generateAssignExpr(const AssignExpr *assign_expr,
                                semantic::SemanticContext &semantic_ctx);
  ExprResult generateCompoundAssignExpr(const AssignExpr *assign_expr,
                                        semantic::SemanticContext &semantic_ctx);
  ExprResult generateCastExpr(const CastExpr *cast_expr,
                              semantic::SemanticContext &semantic_ctx);
  ExprResult generateCallExpr(const CallExpr *call_expr,
                              semantic::SemanticContext &semantic_ctx);
  ExprResult generateIndexExpr(const IndexExpr *index_expr,
                               semantic::SemanticContext &semantic_ctx);
  ExprResult generateMemberExpr(const MemberExpr *member_expr,
                                semantic::SemanticContext &semantic_ctx);
  ExprResult generateMethodCallExpr(const MethodCallExpr *method_call_expr,
                                    semantic::SemanticContext &semantic_ctx);
  ExprResult generateMethodReceiver(const MethodCallExpr *method_call_expr,
                                    semantic::SemanticContext &semantic_ctx);
  Value loadVecLen(Value vec_addr, semantic::TypeId vec_type_id,
                   semantic::SemanticContext &semantic_ctx);
  Value loadVecCapacity(Value vec_addr, semantic::TypeId vec_type_id,
                              semantic::SemanticContext &semantic_ctx);
  void emitVecPush(Value vec_addr, Operand element_operand,
                   semantic::TypeId vec_type_id,
                   semantic::SemanticContext &semantic_ctx);
  Value emitVecRemove(Value vec_addr, Operand index_operand,
                      semantic::TypeId vec_type_id,
                      semantic::SemanticContext &semantic_ctx);
  FunctionId getOrCreateCloneFunction(semantic::TypeId type_id,
                                      semantic::SemanticContext &semantic_ctx);
  FunctionId getOrCreateEqFunction(semantic::TypeId type_id,
                                   semantic::SemanticContext &semantic_ctx);
  Operand applyCoercion(Operand operand, const semantic::ExprInfo &expr_info);
  semantic::TypeId getDereferencedTypeId(
      semantic::TypeId type_id, semantic::DerefKind deref_kind,
      semantic::SemanticContext &semantic_ctx);
  ExprResult generateLetStmt(const LetStmt *let_stmt,
                             semantic::SemanticContext &semantic_ctx);
  ExprResult generateBlockExpr(const BlockExpr *block_expr,
                               semantic::SemanticContext &semantic_ctx);
  void createLocal(semantic::LocalId local_id, Operand initial_operand);
  Value emitAlloca(IRTypeId type_id);
  Value emitLoad(IRTypeId type_id, Value ptr);
  void emitStore(Operand operand, Value ptr);
  Value emitBinary(BinaryOp op, Operand lhs_operand, Operand rhs_operand);
  Value emitCompare(CompareOp op, Operand lhs_operand, Operand rhs_operand);
  Value emitCast(CastOp op, Operand operand, IRTypeId to_type_id);
  std::optional<Value> emitCall(FunctionId func_id, std::vector<Operand> arguments);
  Value emitGetElementPtr(IRTypeId type_id, Value ptr,
                          std::vector<Operand> indices);
  Value emitPhi(IRTypeId type_id, std::vector<PhiIncoming> incomings);
  void emitJump(BlockId target_block_id);
  void emitBranch(Operand condition, BlockId true_block_id,
                  BlockId false_block_id);
  void emitReturn(std::optional<Operand> operand = std::nullopt);
  void generateFunctionBody(semantic::SemanticContext &semantic_ctx);
  void generateEntryMain(semantic::SemanticContext &semantic_ctx);
  Value newValue(IRTypeId type_id);
  BlockId newBlock();
  BasicBlock &getBlock(BlockId block_id);
  BasicBlock &getCurrentBlock();
  bool isCurrentBlockTerminated();
  void setInsertPoint(BlockId block_id);
  void emit(Instruction instruction);
  void registerStruct(semantic::SemanticContext &semantic_ctx);
  void fillStructField(semantic::SemanticContext &semantic_ctx);
  void fillFunctionDef(semantic::SemanticContext &semantic_ctx);
  IRTypeId lowerType(semantic::TypeId semantic_type_id,
                     semantic::SemanticContext &semantic_ctx);
  TypeLayout getTypeLayout(IRTypeId ir_type_id);
  void registerExternalFunctions(semantic::SemanticContext &semantic_ctx);

  Module module_;
  const Crate *crate_;
  StructId next_internal_struct_id_ = 0;
  FunctionId next_runtime_func_id = 0;
  std::unordered_map<IRTypeId, TypeLayout> ir_type_id_to_type_layout_;
  std::unordered_map<semantic::TypeId, IRTypeId>
      semantic_type_id_to_ir_type_id_;
  std::unordered_map<semantic::TypeId, FunctionId> clone_func_ids_;
  std::unordered_map<semantic::TypeId, FunctionId> eq_func_ids_;
  std::unordered_map<semantic::LocalId, Value> localid_to_place_;
  std::vector<LoopContext> loop_stack_;

  std::optional<FunctionId> current_function_id_ = std::nullopt;
  std::optional<BlockId> current_block_id_ = std::nullopt;
  std::optional<std::size_t> current_block_index_ = std::nullopt;
};

} // namespace ir
