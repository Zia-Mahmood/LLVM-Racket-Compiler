#ifndef LLRACKET_AST_AST_H
#define LLRACKET_AST_AST_H

#include "llracket/Lexer/Token.h"
#include <any>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>
#include <vector>

enum ASTKind { AST_Program, AST_Expr };
enum TypeKind { Type_INT, Type_BOOL, Type_VOID, Type_UNKNOWN, Type_ERROR ,Type_VECTOR ,Type_FUNCTION};

// VectorType class to track the types of vector elements

class SemaType {
public:
  virtual ~SemaType() = default;
  virtual TypeKind getKind() const = 0;
};

class BasicType : public SemaType {
  TypeKind Kind;

public:
  BasicType(TypeKind K) : Kind(K) {}
  TypeKind getKind() const override { return Kind; }
};

class VectorType : public SemaType {
private:
  std::vector<SemaType*> ElementTypes;

public:
  VectorType() {}
  VectorType(std::vector<SemaType*> Types) : ElementTypes(Types) {}

  void addElementType(SemaType* Type) { ElementTypes.push_back(Type); }

  SemaType* getElementType(size_t Index) const {
    if (Index >= 0 && Index < ElementTypes.size())
      return ElementTypes[Index];
    return new BasicType(Type_UNKNOWN); // Return unknown type if index is out of bounds
  }

  TypeKind getKind() const override { return Type_VECTOR; }
  size_t getSize() const { return ElementTypes.size(); }

  std::vector<SemaType*> getAllTypes() const { return ElementTypes; }

  bool isEmpty() const { return ElementTypes.empty(); }
  static bool classof(const SemaType *T) {
    return T->getKind() == Type_VECTOR;
  }
};

class AST;
class Program;
typedef llvm::StringMap<std::any> ProgramInfo;
class Expr;
class Prim;
class Int;
class Var;
class Let;
class While;
class Void;
class Set;
class Begin;
class Vector;
class VectorRef;
class VectorSet;
class VectorLength;


// Forward declaration of Bool and If
class Bool;
class If;

class FunctionType;
class Def;
class Apply;



class ASTVisitor {
public:
  virtual ~ASTVisitor() {}
  virtual void visit(Program &) {};
  virtual void visit(Expr &) {};
  virtual void visit(Prim &) {};
  virtual void visit(Int &) = 0;
  virtual void visit(Var &) {};
  virtual void visit(Let &) {};

  // New visitor methods for Bool and If
  virtual void visit(Bool &) {};
  virtual void visit(If &) {};

  // New visitor methods for While, Void, Set, and Begin
  virtual void visit(Set &) {};
  virtual void visit(Begin &) {};
  virtual void visit(Void &) {};
  virtual void visit(While &) {};

 // New visitor methods for Vector
  virtual void visit(Vector &) {};
  virtual void visit(VectorRef &) {};
  virtual void visit(VectorSet &) {};
  virtual void visit(VectorLength &) {};

 /// New visitor methods for Functions
  virtual void visit(Def &) {};
  virtual void visit(Apply &) {};

};

class AST {
public:
  virtual ~AST() {}
  virtual void accept(ASTVisitor &V) = 0;
  virtual ASTKind getASTKind() const = 0;
  virtual SemaType* getType() const { return new BasicType(Type_UNKNOWN); }
};

class Program : public AST {
  std::vector<Def *> Definitions;
  Expr *E;
  ProgramInfo Info;
  SemaType *ProgramType = new BasicType(Type_UNKNOWN);

public:
  Program(Expr *E) : E(E) {};
  Program(Expr *E, ProgramInfo Info) : E(E), Info(Info) {};
  Program(std::vector<Def *> Defs, Expr *Main)
      : Definitions(Defs), E(Main) {}
  Program(std::vector<Def *> Defs, Expr *Main, ProgramInfo Info)
      : Definitions(Defs), E(Main), Info(Info) {}

  const std::vector<Def *> &getDefinitions() const { return Definitions; }
  Expr *getExpr() const { return E; }
  ProgramInfo getInfo() const { return Info; }

  void setType(SemaType* Type) { ProgramType = Type; }
  SemaType* getType() const override { return ProgramType; }

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  virtual ASTKind getASTKind() const override { return AST_Program; }
  static bool classof(const AST *E) { return E->getASTKind() == AST_Program; }
};

// New class for function type
class FunctionType : public SemaType {
  std::vector<SemaType*> ParameterTypes;
  SemaType* ReturnType;
  
public:
  FunctionType(std::vector<SemaType*> ParamTypes, SemaType* RetType)
    : ParameterTypes(ParamTypes), ReturnType(RetType) {};
  
  const std::vector<SemaType*>& getParameterTypes() const { return ParameterTypes;}
  TypeKind getKind() const override { return Type_FUNCTION; }
  SemaType* getReturnType() const { return ReturnType; }
  static bool classof(const SemaType *T) {
    return T->getKind() == Type_FUNCTION;
  }
};

// New class for function definition
class Def {
  Var *Name;
  std::vector<Var*> Parameters;
  std::vector<SemaType*> ParameterTypes;
  SemaType* ReturnType;
  Expr *Body;

public:
  Def(Var *Name, std::vector<Var*> Params, std::vector<SemaType*> ParamTypes,
      SemaType* RetType, Expr *Body)
    : Name(Name), Parameters(Params), ParameterTypes(ParamTypes), 
      ReturnType(RetType), Body(Body) {};
  
  Var* getName() const { return Name; }
  const std::vector<Var*>& getParameters() const { return Parameters; }
  const std::vector<SemaType*>& getParameterTypes() const { return ParameterTypes; }
  SemaType* getReturnType() const { return ReturnType; }
  Expr* getBody() const { return Body; }
};


class Expr : public AST {
public:
  enum ExprKind { ExprPrim, ExprInt, ExprVar, ExprLet, ExprBool, ExprIf , ExprWhile, ExprVoid, ExprSet, ExprBegin , ExprVector, ExprVectorRef, ExprVectorSet, ExprVectorLength ,ExprApply};

private:
  const ExprKind Kind;
  SemaType* ExprType = new BasicType(Type_UNKNOWN);

public:
  // Fix the constructor to be a proper constructor
  Expr(ExprKind Kind) : Kind(Kind) {}

  ExprKind getKind() const { return Kind; }
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  void setType(SemaType* Type) { ExprType = Type; }
  SemaType* getType() const override { return ExprType; }

  virtual ASTKind getASTKind() const override { return AST_Expr; }
  static bool classof(const AST *E) { return E->getASTKind() == AST_Expr; }
};


class Prim : public Expr {
  TokenKind Op;
  Expr *E1 = NULL;
  Expr *E2 = NULL;

public:
  Prim(TokenKind Op) : Expr(ExprPrim), Op(Op) {};
  Prim(TokenKind Op, Expr *E1) : Expr(ExprPrim), Op(Op), E1(E1) {};
  Prim(TokenKind Op, Expr *E1, Expr *E2)
      : Expr(ExprPrim), Op(Op), E1(E1), E2(E2) {};

  TokenKind getOp() const { return Op; };
  Expr *getE1() const { return E1; };
  Expr *getE2() const { return E2; };

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprPrim; }
};

class Int : public Expr {
  StringRef Value;

public:
  Int(StringRef Value) : Expr(ExprInt), Value(Value) {};
  StringRef getValue() const { return Value; };
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprInt; }
};

class Var : public Expr {
  std::string Name;

public:
  Var(StringRef Name) : Expr(ExprVar), Name(Name.str()) {}
  Var(std::string Name):Expr(ExprVar), Name(std::move(Name)) {}
  StringRef getName() const { return StringRef(Name); }
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprVar; }
};

class Let : public Expr {
  Var *VarName = NULL;
  Expr *E1 = NULL;
  Expr *E2 = NULL;

public:
  Let(Var *VarName, Expr *E1, Expr *E2)
      : Expr(ExprLet), VarName(VarName), E1(E1), E2(E2) {};

  Var *getVarName() const { return VarName; };
  Expr *getE1() const { return E1; };
  Expr *getE2() const { return E2; };

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprLet; }
};

// New Bool class for #t / #f
class Bool : public Expr {
  bool Value; // true for #t, false for #f

public:
  Bool(bool Value) : Expr(ExprBool), Value(Value) {};
  bool getValue() const { return Value; };
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprBool; }
};

// New If class for (if cond then else)
class If : public Expr {
  Expr *Cond = NULL;
  Expr *Then = NULL;
  Expr *Else = NULL;

public:
  If(Expr *Cond, Expr *Then, Expr *Else)
      : Expr(ExprIf), Cond(Cond), Then(Then), Else(Else) {};

  Expr *getCond() const { return Cond; };
  Expr *getThen() const { return Then; };
  Expr *getElse() const { return Else; };

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprIf; }
};

class While : public Expr {
  Expr *Cond = NULL;
  Expr *Body = NULL;

public:
  While(Expr *Cond, Expr *Body)
      : Expr(ExprWhile), Cond(Cond), Body(Body) {};

  Expr *getCond() const { return Cond; };
  Expr *getBody() const { return Body; };

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprWhile; }
};

class Void : public Expr {
public:
  Void() : Expr(ExprVoid) {};
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprVoid; }
};

class Set : public Expr {
  Var *VarName = NULL;
  Expr *E = NULL;
public:
  Set(Var *VarName, Expr *E)
      : Expr(ExprSet), VarName(VarName), E(E) {};

      
  Var *getVarName() const { return VarName; };
  Expr *getE() const { return E; };

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprSet; }
};

class Begin : public Expr {
  std::vector<Expr *> Body;
public:
  Begin(std::vector<Expr *> Body)
      : Expr(ExprBegin), Body(Body) {};

  std::vector<Expr *> getBody() const { return Body; };

  virtual void accept(ASTVisitor &V) override { V.visit(*this); }

  static bool classof(const Expr *E) { return E->getKind() == ExprBegin; }
};

class Vector : public Expr {
  std::vector<Expr*> Elements;
  
public:
  Vector(std::vector<Expr*> Elements) : Expr(ExprVector), Elements(Elements) {};
  
  std::vector<Expr*> getElements() const { return Elements; };
  
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }
  
  static bool classof(const Expr *E) { return E->getKind() == ExprVector; }
};

class VectorRef : public Expr {
  Expr* Vector;
  Expr* Index;
  
public:
  VectorRef(Expr* Vector, Expr* Index) : Expr(ExprVectorRef), Vector(Vector), Index(Index) {};
  
  Expr* getVector() const { return Vector; };
  Expr* getIndex() const { return Index; };
  
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }
  
  static bool classof(const Expr *E) { return E->getKind() == ExprVectorRef; }
};

class VectorSet : public Expr {
  Expr* Vector;
  Expr* Index;
  Expr* Value;
  
public:
  VectorSet(Expr* Vector, Expr* Index, Expr* Value) 
    : Expr(ExprVectorSet), Vector(Vector), Index(Index), Value(Value) {};
  
  Expr* getVector() const { return Vector; };
  Expr* getIndex() const { return Index; };
  Expr* getValue() const { return Value; };
  
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }
  
  static bool classof(const Expr *E) { return E->getKind() == ExprVectorSet; }
};

class VectorLength : public Expr {
  Expr* Vector;
  
public:
  VectorLength(Expr* Vector) : Expr(ExprVectorLength), Vector(Vector) {};
  
  Expr* getVector() const { return Vector; };
  
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }
  
  static bool classof(const Expr *E) { return E->getKind() == ExprVectorLength; }
};

// New class for function application
class Apply : public Expr {
  Expr *Function;
  std::vector<Expr*> Arguments;

public:
  Apply(Expr *Function, std::vector<Expr*> Arguments)
    : Expr(ExprApply), Function(Function), Arguments(Arguments) {};
  
  Expr* getFunction() const { return Function; }
  const std::vector<Expr*>& getArguments() const { return Arguments; }
  
  virtual void accept(ASTVisitor &V) override { V.visit(*this); }
  
  static bool classof(const Expr *E) { return E->getKind() == ExprApply; }
};





#endif