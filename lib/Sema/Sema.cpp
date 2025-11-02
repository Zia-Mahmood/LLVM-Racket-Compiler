#include "llracket/Sema/Sema.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"

namespace {



class ProgramCheck : public ASTVisitor {
protected:  // Changed from private to protected so derived class can access
  bool HasError;
  llvm::StringMap<SemaType*> SymbolTable; // Track declared variables
  
  // Map from variable names to their vector types (if they are vectors)
  llvm::StringMap<VectorType> VectorTypeMap;

public:
  ProgramCheck() : HasError(false) {}

  bool hasError() { return HasError; }

  // Method to register a variable's vector type
  void registerVectorType(StringRef VarName, VectorType VT) {
    VectorTypeMap[VarName] = VT;
  }
  
  // Method to get a variable's vector type
  VectorType getVectorType(StringRef VarName) {
    auto It = VectorTypeMap.find(VarName);
    if (It != VectorTypeMap.end()) {
      return It->second;
    }
    return VectorType(); // Return empty vector type if not found
  }

  virtual void visit(Program &Node) override {
    if (Node.getExpr()){
      Node.getExpr()->accept(*this);
      Node.setType(Node.getExpr()->getType());
    }
    else
      HasError = true;
  }

  virtual void visit(Expr &Node) override {
    if (llvm::isa<Prim>(Node) || llvm::isa<Int>(Node) || llvm::isa<Var>(Node) ||
        llvm::isa<Let>(Node) || llvm::isa<Bool>(Node) || llvm::isa<If>(Node) ||
        llvm::isa<While>(Node) || llvm::isa<Void>(Node) ||
        llvm::isa<Set>(Node) || llvm::isa<Begin>(Node) ||
        llvm::isa<Vector>(Node) || llvm::isa<VectorRef>(Node) ||
        llvm::isa<VectorSet>(Node) || llvm::isa<VectorLength>(Node)) {
      Node.accept(*this);
      return;
    }

    HasError = true;
  }

  virtual void visit(Prim &Node) override {
    auto &PrimNode = llvm::cast<Prim>(Node);

    if (PrimNode.getOp() == tok::read) {
      return;
    }

    if (PrimNode.getOp() == tok::minus) {
      if (PrimNode.getE1() and !PrimNode.getE2()){
        PrimNode.getE1()->accept(*this);
        
        if(llvm::isa<Prim>(PrimNode.getE1())){
          Prim *E1 = llvm::cast<Prim>(PrimNode.getE1());
          if (E1->getOp() == tok::read) {
            PrimNode.getE1()->setType(new BasicType(Type_INT));
          }
        }

        if (PrimNode.getE1()->getType()->getKind() != Type_INT) {
          HasError = true;
          llvm::errs() << "Semantic error: Unary minus operator applied to "
                          "non-integer type\n";
          return;
        }
        PrimNode.setType(new BasicType(Type_INT));
        return; 
      }
    }

    if (PrimNode.getOp() == TokenKind::kw_not) {
      if (PrimNode.getE1()){

        PrimNode.getE1()->accept(*this);
        if(llvm::isa<Prim>(PrimNode.getE1())) {
          Prim *E1 = llvm::cast<Prim>(PrimNode.getE1());
          if (E1->getOp() == tok::read ) {
            PrimNode.getE1()->setType(new BasicType(Type_BOOL));
          }
        }

        if (PrimNode.getE1()->getType()->getKind() != Type_BOOL) {
          HasError = true;
          llvm::errs() << "Semantic error: Not operator applied to non-boolean "
                          "type\n";
          return;
        }
        PrimNode.setType(new BasicType(Type_BOOL));

      }
      else{
        HasError = true;
        llvm::errs() << "Semantic error: Not operator needs one boolean type\n";
      }
      return;
    }

    // Arithmetic operators
    if (PrimNode.getOp() == tok::plus || PrimNode.getOp() == tok::minus) {
      if (PrimNode.getE1() && PrimNode.getE2()) {

        PrimNode.getE1()->accept(*this);
        if (llvm::isa<Prim>(PrimNode.getE1())) {
          Prim *E1 = llvm::cast<Prim>(PrimNode.getE1());
          if (E1->getOp() == tok::read) {
            PrimNode.getE1()->setType(new BasicType(Type_INT));
          }
        }

        PrimNode.getE2()->accept(*this);
        if (llvm::isa<Prim>(PrimNode.getE2())) {
          Prim *E2 = llvm::cast<Prim>(PrimNode.getE2());
          if (E2->getOp() == tok::read ) {
            PrimNode.getE2()->setType(new BasicType(Type_INT));
          }
        }

        if (PrimNode.getE1()->getType()->getKind() != Type_INT ||
            PrimNode.getE2()->getType()->getKind() != Type_INT) {
          HasError = true;
          llvm::errs() << "Semantic error: Arithmetic operator applied to "
                          "non-integer type\n";
          return;
        }

        PrimNode.setType(new BasicType(Type_INT));
        return;
      }
      HasError = true;
      llvm::errs() << "Semantic error: Arithmetic operator needs two "
                      "integer type\n";
    }

    // Comparison operators
    if (PrimNode.getOp() == tok::eq || PrimNode.getOp() == tok::lt || PrimNode.getOp() == tok::le || PrimNode.getOp() == tok::gt || PrimNode.getOp() == tok::ge) {
      if (PrimNode.getE1() && PrimNode.getE2()) {

        PrimNode.getE1()->accept(*this);
        if (llvm::isa<Prim>(PrimNode.getE1())) {
          Prim *E1 = llvm::cast<Prim>(PrimNode.getE1());
          if (E1->getOp() == tok::read) {
            PrimNode.getE1()->setType(new BasicType(Type_INT));
          }
        }

        PrimNode.getE2()->accept(*this);
        if (llvm::isa<Prim>(PrimNode.getE2())) {
          Prim *E2 = llvm::cast<Prim>(PrimNode.getE2());
          if (E2->getOp() == tok::read ) {
            PrimNode.getE2()->setType(new BasicType(Type_INT));
          }
        }

        if (PrimNode.getE1()->getType()->getKind() != Type_INT ||
            PrimNode.getE2()->getType()->getKind() != Type_INT) {
          HasError = true;
          llvm::errs() << "Semantic error: Comparison operator applied to non-integer type "<<"\n";
          return;
        }

        PrimNode.setType(new BasicType(Type_BOOL));
        return;
      }
      HasError = true;
      llvm::errs() << "Semantic error: Comparison operator needs two "
                      "integer type\n";
    }
    
    // Logical Operators
    if (PrimNode.getOp() == tok::kw_and || PrimNode.getOp() == tok::kw_or) {
      if (PrimNode.getE1() && PrimNode.getE2()) {

        PrimNode.getE1()->accept(*this);
        if (llvm::isa<Prim>(PrimNode.getE1())) {
          Prim *E1 = llvm::cast<Prim>(PrimNode.getE1());
          if (E1->getOp() == tok::read) {
            PrimNode.getE1()->setType(new BasicType(Type_BOOL));
          }
        }

        PrimNode.getE2()->accept(*this);
        if (llvm::isa<Prim>(PrimNode.getE2())) {
          Prim *E2 = llvm::cast<Prim>(PrimNode.getE2());
          if (E2->getOp() == tok::read) {
            PrimNode.getE2()->setType(new BasicType(Type_BOOL));
          }
        }

        if (PrimNode.getE1()->getType()->getKind() != Type_BOOL ||
            PrimNode.getE2()->getType()->getKind() != Type_BOOL) {
          HasError = true;
          llvm::errs() << "Semantic error: Logical operator applied to "
                          "non-boolean type\n";
          return;
        }

        PrimNode.setType(new BasicType(Type_BOOL));
        return;
      }
      HasError = true;
      llvm::errs() << "Semantic error: Logic operator needs two "
                      "boolean type\n";
    }
  }

  virtual void visit(Int &Node) override { 
    Node.setType(new BasicType(Type_INT));
    return; 
  }
  
  virtual void visit(Bool &Node) override { 
    Node.setType(new BasicType(Type_BOOL));  
    return; 
  }
  
  virtual void visit(Void &Node) override { 
    Node.setType(new BasicType(Type_VOID));
    return; 
  }
  
  // Handle variable usage
  virtual void visit(Var &Node) override {
    if (SymbolTable.count(Node.getName())) {
      Node.setType(SymbolTable[Node.getName()]);
    } else {
      HasError = true;
      llvm::errs() << "Semantic error: Undeclared variable " << Node.getName()
                   << "\n";
    }
    return;
  }

  // Handle Let
  virtual void visit(Let &Node) override {
    auto &LetNode = llvm::cast<Let>(Node);

    LetNode.getE1()->accept(*this);
    if(llvm::isa<Prim>(LetNode.getE1())) {
      Prim *E1 = llvm::cast<Prim>(LetNode.getE1());
      if (E1->getOp() == tok::read) {
        LetNode.getE1()->setType(new BasicType(Type_INT));
      }
    }
    SemaType* initType = LetNode.getE1()->getType();

    // Insert the binding into the symbol table.
    SymbolTable[LetNode.getVarName()->getName()] = initType;
    LetNode.getVarName()->accept(*this);
    LetNode.getVarName()->setType(initType);

    // If binding a vector, register its type
    if (initType->getKind() == Type_VECTOR) {
      if (Vector* VecNode = llvm::dyn_cast<Vector>(LetNode.getE1())) {
        std::vector<SemaType*> ElementTypes;
        for (auto E : VecNode->getElements()) {
          E->accept(*this);
          ElementTypes.push_back(E->getType());
        }
        registerVectorType(LetNode.getVarName()->getName(), VectorType(ElementTypes));
      }
    }

    LetNode.getE2()->accept(*this);
    LetNode.setType(LetNode.getE2()->getType());
    return;
  }

  // Handle If
  virtual void visit(If &Node) override {
    auto &IfNode = llvm::cast<If>(Node);
    IfNode.getCond()->accept(*this);
    if (llvm::isa<Prim>(IfNode.getCond())) {
      Prim *Cond = llvm::cast<Prim>(IfNode.getCond());
      if (Cond->getOp() == tok::read) {
        IfNode.getCond()->setType(new BasicType(Type_BOOL));
      }
    }

    if (IfNode.getCond()->getType()->getKind() != Type_BOOL) {
      HasError = true;
      llvm::errs() << "Semantic error: If condition is not boolean type\n";
      return;
    }

    IfNode.getThen()->accept(*this);
    IfNode.getElse()->accept(*this);
    if (llvm::isa<Prim>(IfNode.getThen()) && llvm::isa<Prim>(IfNode.getElse())) {
      Prim *Then = llvm::cast<Prim>(IfNode.getThen());
      Prim *Else = llvm::cast<Prim>(IfNode.getElse());
      if (Then->getOp() == tok::read && Else->getOp() == tok::read) {
        IfNode.getThen()->setType(new BasicType(Type_INT));
        IfNode.getElse()->setType(new BasicType(Type_INT));
      }
    }
    if (llvm::isa<Prim>(IfNode.getThen())) {
      Prim *Then = llvm::cast<Prim>(IfNode.getThen());
      if (Then->getOp() == tok::read) {
        IfNode.getThen()->setType(IfNode.getElse()->getType());
      }
    }
    if (llvm::isa<Prim>(IfNode.getElse())) {
      Prim *Else = llvm::cast<Prim>(IfNode.getElse());
      if (Else->getOp() == tok::read) {
        IfNode.getElse()->setType(IfNode.getThen()->getType());
      }
    }

    if ((IfNode.getThen()->getType()->getKind() != IfNode.getElse()->getType()->getKind()) ||
        (IfNode.getThen()->getType()->getKind() == Type_UNKNOWN &&
         IfNode.getElse()->getType()->getKind() == Type_UNKNOWN)) {
      IfNode.setType(new BasicType(Type_UNKNOWN));
      HasError = true;
      llvm::errs() << "Semantic error: If branches have different types\n";
      return;
    }

    IfNode.setType(IfNode.getThen()->getType());
    return;
  }

  virtual void visit(While &Node) override {
    auto &WhileNode = llvm::cast<While>(Node);

    WhileNode.getCond()->accept(*this);
    if (llvm::isa<Prim>(WhileNode.getCond())) {
      Prim *Cond = llvm::cast<Prim>(WhileNode.getCond());
      if (Cond->getOp() == tok::read) {
        WhileNode.getCond()->setType(new BasicType(Type_BOOL));
      }
    }

    if (WhileNode.getCond()->getType()->getKind() != Type_BOOL) {
      HasError = true;
      llvm::errs() << "Semantic error: While condition is not boolean type\n";
      return;
    }

    WhileNode.getBody()->accept(*this);
    WhileNode.setType(new BasicType(Type_VOID));
    return;
  }

  virtual void visit(Set &Node) override {
    auto &SetNode = llvm::cast<Set>(Node);
    if (!SymbolTable.count(SetNode.getVarName()->getName())) {
      HasError = true;
      llvm::errs() << "Semantic error: Assignment to undeclared variable " << SetNode.getVarName()->getName() << "\n";
      return;
    }
    
    SetNode.getVarName()->accept(*this);
    SetNode.getE()->accept(*this);

    if (SetNode.getE()->getType()->getKind() != SetNode.getVarName()->getType()->getKind()) {
      HasError = true;
      llvm::errs() << "Semantic error: Assignment type mismatch\n";
      return;
    }

    SetNode.setType(new BasicType(Type_VOID));
    return;
  }

  virtual void visit(Begin &Node) override {
    auto &BeginNode = llvm::cast<Begin>(Node);
    for (auto &Expr : BeginNode.getBody()) {
      Expr->accept(*this);
    }
    Node.setType(BeginNode.getBody().back()->getType());
    return;
  }

  // Vector operations
  virtual void visit(Vector &Node) override {
    auto &VecNode = llvm::cast<Vector>(Node);
    std::vector<SemaType*> ElementTypes;
    
    for (auto Element : VecNode.getElements()) {
      Element->accept(*this);
      ElementTypes.push_back(Element->getType());
    }
    
    // The type of a vector is Type_VECTOR
    VecNode.setType(new VectorType(ElementTypes));
    return;
  }
  
  virtual void visit(VectorRef &Node) override {
    auto &RefNode = llvm::cast<VectorRef>(Node);
    
    RefNode.getVector()->accept(*this);
    if (RefNode.getVector()->getType()->getKind() != Type_VECTOR) {
      HasError = true;
      llvm::errs() << "Semantic error: vector-ref applied to non-vector type\n";
      RefNode.setType(new BasicType(Type_ERROR));
      return;
    }

    RefNode.getIndex()->accept(*this);
    if (RefNode.getIndex()->getType()->getKind() != Type_INT) {
      HasError = true;
      llvm::errs() << "Semantic error: vector-ref index must be an integer\n";
      RefNode.setType(new BasicType(Type_ERROR));
      return;
    }

    // If the index is a constant integer and the vector is a variable, we can determine the type
    if (Int *IndexNode = llvm::dyn_cast<Int>(RefNode.getIndex())) {
      size_t Index;
      IndexNode->getValue().getAsInteger(10, Index);

      // Case 1: Vector is a variable
      if (Var *VecVar = llvm::dyn_cast<Var>(RefNode.getVector())) {
        VectorType VT = getVectorType(VecVar->getName());
        if (VT.getSize() > 0) {
          if (Index < 0 || Index >= VT.getSize()) {
            HasError = true;
            llvm::errs() << "Semantic error: vector-ref index out of bounds\n";
            RefNode.setType(new BasicType(Type_ERROR));
            return;
          }

          RefNode.setType(VT.getElementType(Index));
          return;
        }
      }

      // Case 2: Vector is a literal vector
      if (Vector *VecLiteral = llvm::dyn_cast<Vector>(RefNode.getVector())) {
        const auto &Elements = VecLiteral->getElements();
        if ( Index >= Elements.size()) {
          HasError = true;
          llvm::errs() << "Semantic error: vector-ref index out of bounds\n";
          RefNode.setType(new BasicType(Type_ERROR));
          return;
        }

        RefNode.setType(Elements[Index]->getType());
        return;
      }
    }
    
    // If we can't determine the element type, default to INT for now
    // In a more complete implementation, we'd track vector element types better
    RefNode.setType(new BasicType(Type_INT));
    return;
  }
  
  virtual void visit(VectorSet &Node) override {
    auto &SetNode = llvm::cast<VectorSet>(Node);
    
    SetNode.getVector()->accept(*this);
    if (SetNode.getVector()->getType()->getKind() != Type_VECTOR) {
      HasError = true;
      llvm::errs() << "Semantic error: vector-set! applied to non-vector type\n";
      SetNode.setType(new BasicType(Type_ERROR));
      return;
    }

    SetNode.getIndex()->accept(*this);
    if (SetNode.getIndex()->getType()->getKind() != Type_INT) {
      HasError = true;
      llvm::errs() << "Semantic error: vector-set! index must be an integer\n";
      SetNode.setType(new BasicType(Type_ERROR));
      return;
    }

    SetNode.getValue()->accept(*this);
    
    // If the index is a constant integer and the vector is a variable, we can check type compatibility
    if (Int *IndexNode = llvm::dyn_cast<Int>(SetNode.getIndex())) {
      size_t Index;
      IndexNode->getValue().getAsInteger(10, Index);
      TypeKind expectedType = Type_ERROR;

      // Case 1: Vector is a variable
      if (Var *VecVar = llvm::dyn_cast<Var>(SetNode.getVector())) {
        VectorType VT = getVectorType(VecVar->getName());
        if (VT.getSize() > 0) {
          if (Index < 0 || Index >= VT.getSize()) {
            HasError = true;
            llvm::errs() << "Semantic error: vector-set! index out of bounds\n";
            SetNode.setType(new BasicType(Type_ERROR));
            return;
          }
          expectedType = VT.getElementType(Index)->getKind();
        }
        else{
          HasError = true;
          llvm::errs() << "Semantic error: vector-set! index out of bounds\n";
          SetNode.setType(new BasicType(Type_ERROR));
          return;
        }
      }

      // Case 2: Vector is a literal vector
      if (Vector *VecLiteral = llvm::dyn_cast<Vector>(SetNode.getVector())) {
        const auto &Elements = VecLiteral->getElements();
        if (Index < 0 || Index >= Elements.size()) {
          HasError = true;
          llvm::errs() << "Semantic error: vector-set! index out of bounds\n";
          SetNode.setType(new BasicType(Type_ERROR));
          return;
        }
        expectedType = Elements[Index]->getType()->getKind();
      }

      if (expectedType != Type_ERROR && SetNode.getValue()->getType()->getKind() != expectedType) {
          HasError = true;
          llvm::errs() << "Semantic error: vector-set! value type mismatch at index "<<Index<<"\n";
          SetNode.setType(new BasicType(Type_ERROR)); 
          return;
      }
    }
    
    SetNode.setType(new BasicType(Type_VOID));
    return;
  }
  
  virtual void visit(VectorLength &Node) override {
    auto &LenNode = llvm::cast<VectorLength>(Node);
    
    LenNode.getVector()->accept(*this);
    if (LenNode.getVector()->getType()->getKind() != Type_VECTOR) {
      HasError = true;
      llvm::errs() << "Semantic error: vector-length applied to non-vector type\n";
      LenNode.setType(new BasicType(Type_ERROR));
      return;
    }

    LenNode.setType(new BasicType(Type_INT));
    return;
  }
};

} // namespace

class ProgramCheckWithFunctions : public ProgramCheck {
protected:
  llvm::StringMap<FunctionType*> FunctionTypeMap; // Renamed from FunctionType to FunctionType

public:
  // Method to register a function's type
  void registerFunctionType(StringRef FuncName, const FunctionType &FT) { // Changed parameter type
    FunctionTypeMap[FuncName] = new FunctionType(FT.getParameterTypes(), FT.getReturnType());
    
    // Also register it in the normal symbol table as FUNCTION type
    SymbolTable[FuncName] = new FunctionType(FT.getParameterTypes(), FT.getReturnType()); // Changed constructor
  }
  
  // Method to get a function's type
  FunctionType* getFunctionType(StringRef FuncName) { // Changed return type
    auto It = FunctionTypeMap.find(FuncName);
    if (It != FunctionTypeMap.end()) {
      return It->second;
    }
    // Default empty function type if not found
    return new FunctionType(std::vector<SemaType*>(), new BasicType(Type_UNKNOWN)); // Changed to return pointer
  }

  // Visit a program with function definitions
  using ProgramCheck::visit; // Add this to prevent hiding warnings
  void visit(Program &Node) override {

    if(Node.getDefinitions().empty()){
      Node.getExpr()->accept(*this);
      Node.setType(Node.getExpr()->getType());
      return;
    }
    // First pass: Register all function types in the symbol table
    for (auto *Def : Node.getDefinitions()) {
      StringRef FuncName = Def->getName()->getName();
      const std::vector<SemaType*> &ParamTypes = Def->getParameterTypes();
      SemaType* RetType = Def->getReturnType();
      
      FunctionType FT(ParamTypes, RetType); // Changed to FunctionType
      registerFunctionType(FuncName, FT);
    }
    
    // Second pass: Type check all function bodies
    for (auto *Def : Node.getDefinitions()) {
      // Create a local symbol table for parameters
      llvm::StringMap<SemaType*> OldSymbolTable = SymbolTable;
      
      // Add parameters to the symbol table
      const std::vector<Var*> &Params = Def->getParameters();
      const std::vector<SemaType*> &ParamTypes = Def->getParameterTypes();
      
      for (size_t i = 0; i < Params.size(); ++i) {
        SymbolTable[Params[i]->getName()] = ParamTypes[i]; 
      }
      
      // Type check the function body
      Def->getBody()->accept(*this);
      
      // Check return type
      if (Def->getBody()->getType()->getKind() != Def->getReturnType()->getKind()) {
        HasError = true;
        llvm::errs() << "Semantic error: Function " << Def->getName()->getName()
                     << " has return type " << Def->getReturnType()->getKind()
                     << " but body has type " << Def->getBody()->getType()->getKind() << "\n"; // Updated to getKind()
      }
      
      // Restore the old symbol table
      SymbolTable = OldSymbolTable;
    }
    
    // Type check the main expression
    if (Node.getExpr()) {
      Node.getExpr()->accept(*this);
      Node.setType(Node.getExpr()->getType());
    }
    else {
      HasError = true;
      Node.setType(new BasicType(Type_ERROR));
    }
  }

  void visit(Let &Node) override {
    // Check for function name shadowing
    StringRef VarName = Node.getVarName()->getName();
    if (FunctionTypeMap.count(VarName)) {
      HasError = true;
      llvm::errs() << "Semantic error: Cannot shadow function name with let: "
                   << VarName << "\n";
      Node.setType(new BasicType(Type_ERROR));
      return;
    }
    // Proceed with normal let checking
    ProgramCheck::visit(Node);
  }

  // Method for type-checking function application
  void visit(Apply &Node) override {
    // Check the function expression
    Node.getFunction()->accept(*this);

    if (Node.getFunction()->getType()->getKind() != Type_FUNCTION) {
      HasError = true;
      llvm::errs() << "Semantic error: Expression is not a function\n";
      Node.setType(new BasicType(Type_ERROR));
      return;
    }

    // Get the function type
    // FunctionType* FT = getFunctionType(""); // Changed to FunctionType
    // if (llvm::isa<Var>(Node.getFunction())) {
    //   Var *FuncVar = llvm::cast<Var>(Node.getFunction());
    //   FT = getFunctionType(FuncVar->getName());
    // }
    FunctionType *FT = getFunctionType("");
    if(llvm::isa<FunctionType>(Node.getFunction()->getType())){
      FT = llvm::cast<FunctionType>(Node.getFunction()->getType());
    }
    else if (llvm::isa<Var>(Node.getFunction())) {
      Var *FuncVar = llvm::cast<Var>(Node.getFunction());
      FT = getFunctionType(FuncVar->getName());
    }

    // FunctionType *FT = llvm::cast<FunctionType>(Node.getFunction()->getType());

    // Check the arguments
    const std::vector<Expr*> &Args = Node.getArguments();
    const std::vector<SemaType*> &ParamTypes = FT->getParameterTypes();
    
    if (Args.size() != ParamTypes.size()) {
      HasError = true;
      llvm::errs()
          << "Semantic error: Function called with wrong number of arguments "
          << Args.size() <<" paramtypes: "<< ParamTypes.size() << "\n";
      Node.setType(new BasicType(Type_ERROR));
      return;
    }
    
    for (size_t i = 0; i < Args.size(); ++i) {
      Args[i]->accept(*this);

      if (Args[i]->getType()->getKind() != ParamTypes[i]->getKind()) {
        HasError = true;
        llvm::errs() << "Semantic error: Argument " << i + 1 << " has wrong type\n";
        Node.setType(new BasicType(Type_ERROR));
        return;
      }
    }
    
    // Set the return type as the type of the application
    Node.setType(FT->getReturnType());
  }
};

bool Sema::semantic(AST *Tree) {
  if (!Tree)
    return false;
  // Use the extended ProgramCheck for functions
  Program *PDefs = llvm::dyn_cast<Program>(Tree);
    ProgramCheckWithFunctions Check;
    PDefs->accept(Check);
    return !Check.hasError();
}