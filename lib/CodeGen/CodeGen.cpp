#include "llracket/CodeGen/CodeGen.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"
#include <iostream>
#include <map>

using namespace llvm;

namespace {

// Helper class to track vector types during code generation
class VectorTypeInfo {
public:
  StructType* LLVMType;
  std::vector<SemaType*> ElementTypes;
  std::vector<VectorTypeInfo *> SubVectorTypes; // Store type info for sub-vectors

  VectorTypeInfo() : LLVMType(nullptr) {}
  VectorTypeInfo(StructType *Type, std::vector<SemaType*> Types)
    : LLVMType(Type), ElementTypes(Types) {
    SubVectorTypes.resize(ElementTypes.size(), nullptr);
    }

    void setSubVectorType(unsigned index, VectorTypeInfo *subType) {
      if (index < SubVectorTypes.size()) {
        SubVectorTypes[index] = subType;
      }
    }

    VectorTypeInfo *getSubVectorType(unsigned index) const {
      return (index < SubVectorTypes.size()) ? SubVectorTypes[index] : nullptr;
    }
};

class ToIRVisitor : public ASTVisitor {
  Module *M;
  Function *MainFn; // Declare MainFn as a member variable
  IRBuilder<> Builder;
  Type *VoidTy;
  Type *Int32Ty;
  Type *Int1Ty;
  PointerType *PtrTy;
  Constant *Int32Zero;
  Constant *BoolTrue;
  Constant *BoolFalse;
  Value *V;
  StringMap<Value*> nameMap;
  bool HasError = false;
  std::map<std::string, llvm::Function*> FunctionMap;
  llvm::DenseMap<Value*, VectorTypeInfo> vectorTypeMap; // Track vector types
  Type *BoolTy; 

public:
  ToIRVisitor(Module *M) : M(M), Builder(M->getContext()) {
    BoolTy = Type::getInt1Ty(M->getContext());
    VoidTy = Type::getVoidTy(M->getContext());
    Int32Ty = Type::getInt32Ty(M->getContext());
    Int1Ty = Type::getInt1Ty(M->getContext());
    PtrTy = PointerType::getUnqual(M->getContext());
    Int32Zero = ConstantInt::get(Int32Ty, 0, true);
    BoolTrue = ConstantInt::get(BoolTy, 1, false);
    BoolFalse = ConstantInt::get(BoolTy, 0, false);
  }

  // Helper method to get LLVM type for TypeKind
  Type *getTypeForKind(TypeKind Kind) {
    switch (Kind) {
    case Type_INT:
      return Int32Ty;
    case Type_BOOL:
      return BoolTy;
    case Type_VOID:
      return VoidTy;
    case Type_VECTOR:
      return PtrTy;
    default:
      return Int32Ty; // Default to Int32
    }
  }

  StructType *createVectorType(const std::vector<SemaType *> &ElementTypes) {
    std::vector<Type *> LLVMTypes;
    for (auto Type : ElementTypes) {
      LLVMTypes.push_back(getTypeForKind(Type->getKind()));
    }

    return StructType::get(M->getContext(), LLVMTypes);
  }

  void printVectorFromPtr(Value *VecPtr, VectorTypeInfo &info) {
    StructType *STy = info.LLVMType;
    for (unsigned i = 0; i < info.ElementTypes.size(); ++i) {
      TypeKind Kind = info.ElementTypes[i]->getKind();

      llvm::errs() << "Print Error: unknown nested vector pointer "<<Kind<< "\n";
      Value *EltPtr = Builder.CreateStructGEP(STy, VecPtr, i, "elt_ptr");
      if (Kind == Type_VECTOR) {
        // VectorTypeInfo *subInfo = info.getSubVectorType(i);
        // if (subInfo) {
        //   Value *SubVecPtr = Builder.CreateLoad(PtrTy, EltPtr, "subvec_ptr");
        //   Value *SubVecPtrCast = Builder.CreateBitCast(
        //       SubVecPtr, subInfo->LLVMType->getPointerTo(), "subvec_cast");
        //   printVectorFromPtr(SubVecPtrCast, *subInfo);
        // } else {
        //   errs() << "Print Error: no type info for sub-vector\n";
        // }
        VectorTypeInfo *subInfo = info.getSubVectorType(i);
        Value *SubVecPtr = Builder.CreateLoad(PtrTy, EltPtr, "subvec_ptr");
        if (subInfo) {
          // Fix: Use PointerType::get instead of getPointerTo
          Value *SubVecPtrCast = Builder.CreateBitCast(
              SubVecPtr, PointerType::get(subInfo->LLVMType, 0), "subvec_cast");
          printVectorFromPtr(SubVecPtrCast, *subInfo);
        } else {
          // Fallback: Look up SubVecPtr, not VecPtr
          auto It = vectorTypeMap.find(SubVecPtr);
          if (It != vectorTypeMap.end()) {
            printVectorFromPtr(SubVecPtr, It->second);
          } else {
            llvm::errs() << "Print Error: No type info for sub-vector at index "
                         << i << "\n";
          }
        }
        }
        else {
          Value *EltVal =
              Builder.CreateLoad(getTypeForKind(Kind), EltPtr, "elt_val");
          if (Kind == Type_BOOL) {
            llvm::FunctionType *WBTy = llvm::FunctionType::get(VoidTy, {BoolTy}, false);
            Function *WB = M->getFunction("write_bool");
            if (!WB)
              WB = Function::Create(WBTy, GlobalValue::ExternalLinkage,
                                    "write_bool", M);
            Builder.CreateCall(WBTy, WB, {EltVal});
          } else {
            llvm::FunctionType *WITy = llvm::FunctionType::get(VoidTy, {Int32Ty}, false);
            Function *WI = M->getFunction("write_int");
            if (!WI)
              WI = Function::Create(WITy, GlobalValue::ExternalLinkage,
                                    "write_int", M);
            Builder.CreateCall(WITy, WI, {EltVal});
          }
        }
    }
  }
  
  // Create a struct type for vectors
  void run(AST *Tree) {
    llvm::FunctionType *MainFty = llvm::FunctionType::get(Int32Ty, {Int32Ty, PtrTy}, false);
    MainFn = Function::Create(MainFty, GlobalValue::ExternalLinkage, "main", M);
        Function::Create(MainFty, GlobalValue::ExternalLinkage, "main", M);
    BasicBlock *BB = BasicBlock::Create(M->getContext(), "entry", MainFn);
    Builder.SetInsertPoint(BB);
    Tree->accept(*this);

    if (Tree->getType()->getKind() == Type_BOOL) {
      llvm::FunctionType *WBTy = llvm::FunctionType::get(VoidTy, {Int32Ty}, false);
      Function *WB = M->getFunction("write_bool");
      if (!WB)
        WB = Function::Create(WBTy, GlobalValue::ExternalLinkage, "write_bool", M);
      Builder.CreateCall(WBTy, WB, {V});
    } else if (Tree->getType()->getKind() == Type_VECTOR) {
      auto *Prog = dyn_cast<Program>(Tree);
      if (llvm::isa<Var>(Prog->getExpr()) || llvm::isa<Let>(Prog->getExpr())) {
        Value *VecPtr = Builder.CreateLoad(PtrTy, V, "vec_load");
        auto It = vectorTypeMap.find(VecPtr);
        if (It == vectorTypeMap.end()) {
          It = vectorTypeMap.find(V); // Fallback to slot if load not found
        }
        if (It != vectorTypeMap.end()) {
          printVectorFromPtr(VecPtr, It->second);
        } else {
          errs() << "Print Error: vector result not found in type map\n";
        }
      } else {
        auto It = vectorTypeMap.find(V);
        if (It != vectorTypeMap.end()) {
          printVectorFromPtr(V, It->second);
        } else {
          errs() << "Print Error: vector result not found in type map\n";
        }
      }
    } else {
      llvm::FunctionType *WITy = llvm::FunctionType::get(VoidTy, {Int32Ty}, false);
      Function *WI = M->getFunction("write_int");
      if (!WI)
        WI = Function::Create(WITy, GlobalValue::ExternalLinkage, "write_int",
                              M);
      Builder.CreateCall(WITy, WI, {V});
    }
    Builder.CreateRet(Int32Zero);
  }

  virtual void visit(Expr &Node) override {
    if (llvm::isa<Prim>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Int>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Var>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Let>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Bool>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<If>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<While>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Void>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Set>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Begin>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Vector>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<VectorRef>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<VectorSet>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<VectorLength>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Apply>(Node)) {  // Add this check
      Node.accept(*this);
      return;
    }
  };

  virtual void visit(Prim &Node) override {
    if (Node.getOp() == tok::read) {
      Function *ReadFn = M->getFunction("read_value");
      if (!ReadFn) {
        llvm::FunctionType *ReadFty = llvm::FunctionType::get(Int32Ty, {Int32Ty}, false);
        ReadFn = Function::Create(ReadFty, GlobalValue::ExternalLinkage,
                                  "read_value", M);
      }
      Value *TyArg = ConstantInt::get(
          Int32Ty, Node.getType()->getKind() == Type_BOOL ? 1 : 0);
      V = Builder.CreateCall(ReadFn, {TyArg},"readval");
      return;
    }

    Value *E1 = nullptr, *E2 = nullptr;
    if (Node.getE1()) {
      Node.getE1()->accept(*this);
      E1 = V;
    }
    if (Node.getE2()) {
      Node.getE2()->accept(*this);
      E2 = V;
    }

    switch (Node.getOp()) {
    case tok::plus:
      V = Builder.CreateAdd(E1, E2, "addtmp");
      break;
    case tok::minus:
      if (E2)
        V = Builder.CreateSub(E1, E2, "subtmp");
      else
        V = Builder.CreateNeg(E1, "negtmp");
      break;
    case tok::eq:
      V = Builder.CreateICmpEQ(E1, E2, "eqtmp");
      break;
    case tok::lt:
      V = Builder.CreateICmpSLT(E1, E2, "lttmp");
      break;
    case tok::le:
      V = Builder.CreateICmpSLE(E1, E2, "letmp");
      break;
    case tok::gt:
      V = Builder.CreateICmpSGT(E1, E2, "gttmp");
      break;
    case tok::ge:
      V = Builder.CreateICmpSGE(E1, E2, "getmp");
      break;
    case tok::kw_and:
      V = Builder.CreateAnd(E1, E2, "andtmp");
      break;
    case tok::kw_or:
      V = Builder.CreateOr(E1, E2, "ortmp");
      break;
    case tok::kw_not:
      V = Builder.CreateNot(E1, "nottmp");
      break;
    default:
      llvm::errs() << "CodeGen error: Unknown operator\n";
    }
  };

  virtual void visit(Bool &Node) override {
    V = Node.getValue() ? ConstantInt::get(Type::getInt1Ty(M->getContext()), 1)
                        : ConstantInt::get(Type::getInt1Ty(M->getContext()), 0);
  };

  virtual void visit(Int &Node) override {
    int Intval;
    Node.getValue().getAsInteger(10, Intval);
    V = ConstantInt::get(Int32Ty, Intval, true);
  };

  virtual void visit(Var &Node) override {
    StringRef VarName = Node.getName();
    auto it = nameMap.find(VarName);
    if (FunctionMap.find(VarName.str()) != FunctionMap.end()) {
      // It's a top-level function
      V = FunctionMap[VarName.str()];
      return;
    }
    else if(nameMap.find(VarName) != nameMap.end()){
      Value *A = it->second;
      if (Node.getType()->getKind() == Type_VECTOR) {
        V = A;
      } else {
        Type *LoadTy = Node.getType()->getKind() == Type_BOOL ? BoolTy : Int32Ty;
        V = Builder.CreateLoad(LoadTy, A, VarName);
      }
    } else {
      llvm::errs() << "CodeGen error: Undeclared variable " << VarName << "\n";
      return;
    }
  };

  virtual void visit(Let &Node) override {
    Var *VN = Node.getVarName();
    StringRef VarName = VN->getName();

    Node.getE1()->accept(*this);
    Value *BindingValue = V;

    Value *Old = nullptr;
    auto It = nameMap.find(VarName);
    if (It != nameMap.end()) {
      Old = It->second;
    }

    Value *Slot;
    if (VN->getType()->getKind() == Type_VECTOR) {
      Slot = Builder.CreateAlloca(BindingValue->getType(), nullptr, VarName);
      auto VecIt = vectorTypeMap.find(BindingValue);
      if (VecIt != vectorTypeMap.end()) {
        vectorTypeMap[Slot] = VecIt->second;
      }
    } else {
      Type *AllocaTy =
          (VN->getType()->getKind() == Type_BOOL) ? BoolTy : Int32Ty;
      Slot = Builder.CreateAlloca(AllocaTy, nullptr, VarName);
    }

    Builder.CreateStore(BindingValue, Slot);
    nameMap[VarName] = Slot;
    Node.getE2()->accept(*this);
    if(Old){
      nameMap[VarName] = Old;
    } else if (Node.getE2()->getType()->getKind() == Type_VECTOR) {
      return;
    } else {
      nameMap.erase(VarName);
    }
  }

  virtual void visit(If &Node) override {
    Function *TheFunction = Builder.GetInsertBlock()->getParent();
    
    // Determine result type
    Type *ResultType;
    if (Node.getType()->getKind() == Type_BOOL) {
      ResultType = BoolTy;
    } else if (Node.getType()->getKind() == Type_VECTOR) {
      ResultType = PtrTy;
    } else {
      ResultType = Int32Ty;
    }

    BasicBlock *ThenBB =
        BasicBlock::Create(M->getContext(), "then", TheFunction);
    BasicBlock *ElseBB =
        BasicBlock::Create(M->getContext(), "else", TheFunction);
    BasicBlock *MergeBB =
        BasicBlock::Create(M->getContext(), "ifcont", TheFunction);

    // Generate condition code
    Node.getCond()->accept(*this);
    // Ensure the condition is of type i1
    if (!V->getType()->isIntegerTy(1)) {
      V = Builder.CreateICmpNE(V, ConstantInt::get(V->getType(), 0), "cond");
    }
    Builder.CreateCondBr(V, ThenBB, ElseBB);

    // Emit Then block
    Builder.SetInsertPoint(ThenBB);
    Node.getThen()->accept(*this);
    Value *ThenV = V;
    if (Node.getType()->getKind() == Type_VECTOR) {
      bool isVariableSlot = false;
      for (const auto &pair : nameMap) {
        if (pair.second == ThenV) {
          isVariableSlot = true;
          break;
        }
      }
      if (isVariableSlot) {
        ThenV = Builder.CreateLoad(PtrTy, ThenV, "then_vec_load");
      }
    }
    // If ThenV is not already the right type, extend or cast it
    if (ThenV->getType() != ResultType) {
      if (ResultType->isIntegerTy(1) && ThenV->getType()->isIntegerTy()) {
        ThenV = Builder.CreateICmpNE(ThenV, ConstantInt::get(ThenV->getType(), 0), "boolthen");
      } else if (ResultType->isIntegerTy() && ThenV->getType()->isIntegerTy(1)) {
        ThenV = Builder.CreateZExt(ThenV, ResultType, "thenext");
      }
    }
    Builder.CreateBr(MergeBB);
    ThenBB = Builder.GetInsertBlock(); // Update then block pointer.

    // Emit Else block
    Builder.SetInsertPoint(ElseBB);
    Node.getElse()->accept(*this);
    Value *ElseV = V;
    if (Node.getType()->getKind() == Type_VECTOR) {
      bool isVariableSlot = false;
      for (const auto &pair : nameMap) {
        if (pair.second == ElseV) {
          isVariableSlot = true;
          break;
        }
      }
      if (isVariableSlot) {
        ElseV = Builder.CreateLoad(PtrTy, ElseV, "else_vec_load");
      }
    }
    // If ElseV is not already the right type, extend or cast it
    if (ElseV->getType() != ResultType) {
      if (ResultType->isIntegerTy(1) && ElseV->getType()->isIntegerTy()) {
        ElseV = Builder.CreateICmpNE(ElseV, ConstantInt::get(ElseV->getType(), 0), "boolelse");
      } else if (ResultType->isIntegerTy() && ElseV->getType()->isIntegerTy(1)) {
        ElseV = Builder.CreateZExt(ElseV, ResultType, "elseext");
      }
    }
    Builder.CreateBr(MergeBB);
    ElseBB = Builder.GetInsertBlock(); // Update else block pointer.

     // Emit Merge block
      Builder.SetInsertPoint(MergeBB);
      PHINode *PN = Builder.CreatePHI(ResultType, 2, "iftmp");
      PN->addIncoming(ThenV, ThenBB);
      PN->addIncoming(ElseV, ElseBB);

      V = PN;
      if (Node.getType()->getKind() == Type_VECTOR) {
        // Set type info for PHI node
        auto ItThen = vectorTypeMap.find(ThenV);
        auto ItElse = vectorTypeMap.find(ElseV);
        if (ItThen != vectorTypeMap.end()) {
          vectorTypeMap[V] = ItThen->second;
        } if (ItElse != vectorTypeMap.end()) {
          vectorTypeMap[V] = ItElse->second;
        } else {
          errs() << "Error: no type info for either branch vector\n";
        }
      }
  }

  virtual void visit(While &Node) override {
    Function *TheFunction = Builder.GetInsertBlock()->getParent();

    // Create basic blocks for the loop
    BasicBlock *CondBB = BasicBlock::Create(M->getContext(), "while.cond", TheFunction);
    BasicBlock *BodyBB = BasicBlock::Create(M->getContext(), "while.body", TheFunction);
    BasicBlock *AfterBB = BasicBlock::Create(M->getContext(), "while.end", TheFunction);

    // Branch to the condition block
    Builder.CreateBr(CondBB);

    // Emit condition block
    Builder.SetInsertPoint(CondBB);
    Node.getCond()->accept(*this);
    // Ensure the condition is of type i1
    if (!V->getType()->isIntegerTy(1)) {
      V = Builder.CreateICmpNE(V, ConstantInt::get(V->getType(), 0), "whilecond");
    }
    Builder.CreateCondBr(V, BodyBB, AfterBB);

    // Emit body block
    Builder.SetInsertPoint(BodyBB);
    Node.getBody()->accept(*this);
    Builder.CreateBr(CondBB); // Loop back to condition

    // Set insertion point to after loop
    Builder.SetInsertPoint(AfterBB);
    V = ConstantInt::get(Int32Ty, 0); // While loop returns 0 (void)
  }

  virtual void visit(Set &Node) override {
    StringRef VarName = Node.getVarName()->getName();
    auto It = nameMap.find(VarName);
    if (It == nameMap.end()) {
      llvm::errs() << "CodeGen error: Undeclared variable " << VarName << "\n";
      return;
    }
    
    Node.getE()->accept(*this);
    Value *Value = V;
    
    Builder.CreateStore(Value, It->second);
    V = ConstantInt::get(Int32Ty, 0); // Set! returns void
  }

  virtual void visit(Begin &Node) override {
    for (auto &E : Node.getBody()) {
      E->accept(*this);
    }
  }
  
  virtual void visit(Void &Node) override {
    V = ConstantInt::get(Int32Ty, 0);
  }

  // Vector operations - simplified implementations that will definitely work
  virtual void visit(Vector &Node) override {
    auto &VecNode = llvm::cast<Vector>(Node);
    std::vector<Expr*> Elements = VecNode.getElements();
    int len = Elements.size();
    
    // Collect element types and values
    std::vector<SemaType*> ElementTypes;
    std::vector<Value *> ElementValues;
    std::vector<VectorTypeInfo *> SubVectorInfos;

    for (auto *Element : Elements) {
      Element->accept(*this);
      ElementTypes.push_back(Element->getType());
       if (Element->getType()->getKind() == Type_VECTOR && llvm::isa<Var>(Element)) {
            // For vector variables, load the actual vector pointer
            Var *VarNode = llvm::cast<Var>(Element);
            auto It = nameMap.find(VarNode->getName());
            if (It == nameMap.end()) {
              llvm::errs() << "CodeGen error: unknown vector variable " << VarNode->getName() << "\n";
              V = Constant::getNullValue(Int32Ty);
              return;
            }
            Value *VectorPtr = Builder.CreateLoad(PtrTy, It->second, "vec_ptr");

            // Load the element
            V = VectorPtr;
            auto SlotIt = vectorTypeMap.find(It->second);
            if (SlotIt != vectorTypeMap.end()) {
              vectorTypeMap[V] = SlotIt->second;
            }
        }
        ElementValues.push_back(V);
        if (Element->getType()->getKind() == Type_VECTOR) {
          auto It = vectorTypeMap.find(V);
          if (It != vectorTypeMap.end()) {
            SubVectorInfos.push_back(&It->second);
          } else {
            SubVectorInfos.push_back(nullptr);
          }
        } else {
          SubVectorInfos.push_back(nullptr);
        }
    }
    
    // Create a vector struct type
    StructType *VecType = createVectorType(ElementTypes);
    
    // Allocate memory for the vector
    Value *VectorPtr = Builder.CreateAlloca(VecType, nullptr, "vector");
    // pointer to the first element (the struct)

    // Store elements in the vector
    for (int i = 0; i < len; i++) {
      // Use the proper GEP instruction for structs
      Value *ElementPtr = Builder.CreateStructGEP(VecType, VectorPtr, i, "element_ptr");
      Builder.CreateStore(ElementValues[i], ElementPtr);
    }
    VectorTypeInfo Info(VecType, ElementTypes);
    for (unsigned i = 0; i < ElementTypes.size(); ++i) {
      if (ElementTypes[i]->getKind() == Type_VECTOR && SubVectorInfos[i]) {
        Info.setSubVectorType(i, SubVectorInfos[i]);
      }
    }
    vectorTypeMap[VectorPtr] = Info;
    // Return the vector pointer
    V = VectorPtr;
  }
  
  virtual void visit(VectorRef &Node) override {
    auto &RefNode = llvm::cast<VectorRef>(Node);
    
    // Get vector and index
    RefNode.getVector()->accept(*this);
    Value *VectorSlot = V;

    auto It = vectorTypeMap.find(VectorSlot);

    if (It == vectorTypeMap.end() && !llvm::isa<Var>(RefNode.getVector())) {
      llvm::errs() << "CodeGen error: unknown vector slot in ref\n";
      V = Constant::getNullValue(Int32Ty);
      return;
    }
    StructType *VecType = It->second.LLVMType;
    auto &kinds = It->second.ElementTypes;

    // If the vector expression is a variable, load the actual vector pointer
    Value *VectorPtr;
    if (llvm::isa<Var>(RefNode.getVector()) ) {
      VectorPtr = Builder.CreateLoad(PtrTy, VectorSlot, "vec_ptr");
    } else {
      VectorPtr = VectorSlot; // For literals, it's already the vector pointer
    }

    RefNode.getIndex()->accept(*this);
    Value *Index = V;
    
    // Convert index to constant if possible
    int Idx = 0;
    if (ConstantInt *ConstIndex = dyn_cast<ConstantInt>(Index)) {
      Idx = ConstIndex->getSExtValue();
    } else {
      llvm::errs() << "Warning: Non-constant index in vector-ref, assuming index 0\n";
    }

      // bounds check
      if ((unsigned)Idx >= kinds.size()) {
        llvm::errs() << "CodeGen error: index OOB in ref\n";
        V = Constant::getNullValue(Int32Ty);
        return;
      }

    // Try to get element using struct GEP if we have type info
    Value *ElementPtr =  Builder.CreateStructGEP(VecType, VectorPtr, Idx, "elt_ptr");
    Type *LoadType = getTypeForKind(kinds[Idx]->getKind());

    // Load the element
    V = Builder.CreateLoad(LoadType, ElementPtr, "vector_element");
    // If the element is a vector, store its type info in vectorTypeMap
    if (kinds[Idx]->getKind() == Type_VECTOR) {
      VectorTypeInfo *subInfo = It->second.getSubVectorType(Idx);
      if (subInfo) {
        vectorTypeMap[V] = *subInfo;
      } else {
        llvm::errs() << "Warning: no sub-vector type info for index " << Idx
                     << "\n";
      }
    }
  }
  
  virtual void visit(VectorSet &Node) override {
    auto &SetNode = llvm::cast<VectorSet>(Node);
    
    // Get vector, index, and value
    SetNode.getVector()->accept(*this);
    Value *VectorSlot = V; // For variables, this is %v; for literals, %vector

    // Look up type info using VectorSlot
    auto It = vectorTypeMap.find(VectorSlot);
    if (It == vectorTypeMap.end()) {
      llvm::errs() << "CodeGen error: unknown vector slot in set!\n";
      V = Int32Zero;
      return;
    }
    StructType *VecType = It->second.LLVMType;
    auto &kinds = It->second.ElementTypes;

    // Determine if we need to load the vector pointer
    Value *VectorPtr;
    if (llvm::isa<Var>(SetNode.getVector())) {
      VectorPtr = Builder.CreateLoad(PtrTy, VectorSlot, "vec_ptr");
    } else {
      VectorPtr = VectorSlot; // For literals or expressions, it's already the
                              // vector pointer
    }

    SetNode.getIndex()->accept(*this);
    Value* Index = V;

    // Convert index to constant if possible
    int Idx = 0;
    if (ConstantInt *ConstIndex = dyn_cast<ConstantInt>(Index)) {
      Idx = ConstIndex->getSExtValue();
    } else {
      errs()
          << "Warning: Non-constant index in vector-set!, assuming index 0\n";
    }

    // Bounds check
    if ((unsigned)Idx >= kinds.size()) {
      errs() << "CodeGen error: index OOB in set!\n";
      V = Int32Zero;
      return;
    }

    // Get element pointer using VectorPtr
    Value *ElementPtr =
        Builder.CreateStructGEP(VecType, VectorPtr, Idx, "elt_ptr");

    SetNode.getValue()->accept(*this);
    Value *SetValue = V;

    // Store the value
    Builder.CreateStore(SetValue, ElementPtr);


    // vector-set! returns void
    V = ConstantInt::get(Int32Ty, 0);
  }
  
  virtual void visit(VectorLength &Node) override {
    auto &LenNode = llvm::cast<VectorLength>(Node);
    
    // Get vector
    LenNode.getVector()->accept(*this);
    Value *VecPtr = V;
    
    // Try to determine the vector length from tracked type information
    auto It = vectorTypeMap.find(VecPtr);
    unsigned len = 0;
    if (It != vectorTypeMap.end())
      len = It->second.ElementTypes.size();
    else
      llvm::errs() << "CodeGen error: unknown vector ptr in length\n";

    V = ConstantInt::get(Int32Ty, len);

    // If we can't determine the exact length, return a default
    // In a real implementation we would try harder to get the actual length
    //V = ConstantInt::get(Int32Ty, 0);
  }

  virtual void visit(Program &Node) override {

    if(Node.getDefinitions().empty()){
      Node.getExpr()->accept(*this);
      return;
    }
    // First pass: create function declarations for all functions
    for (auto *Def : Node.getDefinitions()) {
      std::string FuncName = Def->getName()->getName().str();
      
      // Get parameter types
      std::vector<llvm::Type*> ParamTypes;
      for (auto ParamType : Def->getParameterTypes()) {
        ParamTypes.push_back(getTypeForKind(ParamType->getKind()));
      }
      
      // Get return type
      Type *RetType = getTypeForKind(Def->getReturnType()->getKind());
      
      // Create function type
      llvm::FunctionType *FuncType = llvm::FunctionType::get(RetType, ParamTypes, false);
      
      // Create function
      Function *Func = Function::Create(FuncType, GlobalValue::ExternalLinkage, 
                                        FuncName, M);
      
      // // Name function parameters
      // unsigned Idx = 0;
      // for (auto &Arg : Func->args()) {
      //   Arg.setName(Def->getParameters()[Idx]->getName());
      //   ++Idx;
      // }
      
      // Add function to map
      FunctionMap[FuncName] = Func;
    }
    
    // Second pass: generate code for function bodies
    for (auto *Def : Node.getDefinitions()) {
      generateFunctionBody(Def);
    }
    BasicBlock *MainBB = &MainFn->getEntryBlock();
    Builder.SetInsertPoint(MainBB);
    // Generate code for the main expression
    Node.getExpr()->accept(*this);
  }

  void generateFunctionBody(Def *FuncDef) {
    std::string FuncName = FuncDef->getName()->getName().str();
    Function *Func = FunctionMap[FuncName];
    
    // Create entry block
    BasicBlock *BB = BasicBlock::Create(M->getContext(), "entry", Func);
    Builder.SetInsertPoint(BB);
    
    // Save the previous variable map
    StringMap<Value*> OldNameMap = nameMap;
    nameMap.clear();
    
    // Add parameters to the variable map
    size_t i = 0;
    for (auto &Arg : Func->args()) {
      llvm::AllocaInst *Alloca = Builder.CreateAlloca(
          getTypeForKind(FuncDef->getParameterTypes()[i]->getKind()), nullptr,
          FuncDef->getParameters()[i]->getName());
      Builder.CreateStore(&Arg, Alloca);
      nameMap[FuncDef->getParameters()[i]->getName()] = Alloca;
      i++;
    }

    // Generate code for the function body
    FuncDef->getBody()->accept(*this);
    
    // Create return instruction
    Builder.CreateRet(V);
    
    // Restore the variable map
    nameMap = OldNameMap;
  }

  virtual void visit(Apply &Node) override {
    // Generate code for the function
    Node.getFunction()->accept(*this);
    
    // If the function is a variable, get the function from the map
    Function *Func = nullptr;
    if (llvm::isa<Var>(Node.getFunction())) {
      Var *FuncVar = llvm::cast<Var>(Node.getFunction());
      std::string FuncName = FuncVar->getName().str();
      Func = FunctionMap[FuncName];
    } else {
      // Handle function pointers if needed
      llvm::errs() << "Error: Only named functions are supported\n";
      HasError = true;
      return;
    }
    
    // Generate code for the arguments
    std::vector<Value*> ArgValues;
    for (auto *Arg : Node.getArguments()) {
      Arg->accept(*this);
      ArgValues.push_back(V);
    }
    
    // Call the function
    V = Builder.CreateCall(Func, ArgValues, "calltmp");
  }
};

} // namespace

void CodeGen::compile(AST *Tree) {
  ToIRVisitor ToIR(M);
  ToIR.run(Tree);
}