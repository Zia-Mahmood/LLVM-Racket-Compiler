#include "llracket/AST/AST.h"
#include "llracket/Passes/RCO.h"
#include "llvm/ADT/StringRef.h"
#include <llvm/Support/Casting.h>
#include <sstream>
#include <string>

// Global counter to generate unique temporary variable names.
static int tempCounter = 0;
static std::string generateTempName() {
  std::ostringstream oss;
  oss << "tmp" << ++tempCounter;
  return oss.str();
}

// Returns true if E is atomic (i.e. an Int, Var, or Bool).
static bool isAtomic(Expr *E) {
  return llvm::isa<Int>(E) || llvm::isa<Var>(E) || llvm::isa<Bool>(E) || llvm::isa<Void>(E);
}

// Forward declaration for recursive transformation.
static Expr *removeComplexOperands(Expr *E);

// Helper: If an expression is not atomic, wrap it in a let binding with a fresh
// temporary.
static Expr *ensureAtomic(Expr *E) {
  E = removeComplexOperands(E);
  if (isAtomic(E))
    return E;
  std::string tmpName = generateTempName();
  Var *TmpVar = new Var(llvm::StringRef(tmpName));
  TmpVar->setType(E->getType());
  Let *TmpLet = new Let(TmpVar, E, TmpVar);;
  TmpLet->setType(E->getType());
  // Create: (let ([tmpName E]) (Var tmpName))
  return TmpLet;
}

// Main recursive function that traverses and transforms the AST.
static Expr *removeComplexOperands(Expr *E) {
  if (isAtomic(E)) {
    // Atomic expressions remain unchanged.
    return E;
  }
  // For Prim nodes, process operands.
  if (llvm::isa<Prim>(E)) {
    Prim *P = llvm::cast<Prim>(E);
    Expr *newE1 = nullptr, *newE2 = nullptr;
    if (P->getE1()) {
      // Recursively remove complexity from E1.
      newE1 = ensureAtomic(P->getE1());
    }
    if (P->getE2()) {
      newE2 = ensureAtomic(P->getE2());
    }
    Prim *newPrim = new Prim(P->getOp(), newE1, newE2);
    newPrim->setType(P->getType());
    return newPrim;
  }
  // For If nodes, process condition and both branches.
  if (llvm::isa<If>(E)) {
    If *IfE = llvm::cast<If>(E);
    Expr *cond = ensureAtomic(IfE->getCond());
    Expr *thenE = removeComplexOperands(IfE->getThen());
    Expr *elseE = removeComplexOperands(IfE->getElse());

    If *newIf = new If(cond, thenE, elseE);
    newIf->setType(E->getType());
    return newIf;
  }
  // For Let nodes, process the bound expression and the body.
  if (llvm::isa<Let>(E)) {
    Let *L = llvm::cast<Let>(E);
    Expr *newE1 = removeComplexOperands(L->getE1());
    Expr *newE2 = removeComplexOperands(L->getE2());
    Let *NL = new Let(L->getVarName(), newE1, newE2);
    // Propagate the original Let’s type (if it was already inferred)
    NL->setType(L->getType());
    return NL;
  }

  // For While nodes: process the condition and body.
  if (llvm::isa<While>(E)) {
    While *W = llvm::cast<While>(E);
    Expr *cond = ensureAtomic(W->getCond());
    Expr *body = removeComplexOperands(W->getBody());
    While *newWhile = new While(cond, body);
    newWhile->setType(body->getType());
    return newWhile;
  }

  // For Set nodes: process the value being set.
  if (llvm::isa<Set>(E)) {
    Set *S = llvm::cast<Set>(E);
    Expr *rhs = removeComplexOperands(S->getE());
    Set *newSet = new Set(S->getVarName(), rhs);
    newSet->setType(rhs->getType());
    return newSet;
  }

  // For Begin nodes: process each expression in the block.
  if (llvm::isa<Begin>(E)) {
    Begin *B = llvm::cast<Begin>(E);
    std::vector<Expr *> newBody;
    for (Expr *SubE : B->getBody()) {
      newBody.push_back(removeComplexOperands(SubE));
    }
    Begin *newBodyExpr = new Begin(newBody);
    newBodyExpr->setType(B->getType());
    return newBodyExpr;
  }

  // For Void nodes: return as-is.
  if (llvm::isa<Void>(E)) {
    return E;
  }

  if (llvm::isa<Vector>(E)) {
    Vector *V = llvm::cast<Vector>(E);
    std::vector<Expr *> newElements;
    for (Expr *Elem : V->getElements()) {
      newElements.push_back(removeComplexOperands(Elem));
    }
    Vector *newVector = new Vector(newElements);
    newVector->setType(V->getType());
    return newVector;
  }

  if (llvm::isa<VectorRef>(E)) {
    VectorRef *VR = llvm::cast<VectorRef>(E);
    Expr *newVector = removeComplexOperands(VR->getVector());
    Expr *newIndex = ensureAtomic(VR->getIndex());
    VectorRef *newVectorRef = new VectorRef(newVector, newIndex);
    newVectorRef->setType(VR->getType());
    return newVectorRef;
  }

  if (llvm::isa<VectorSet>(E)) {
    VectorSet *VS = llvm::cast<VectorSet>(E);
    Expr *newVector = removeComplexOperands(VS->getVector());
    Expr *newIndex = ensureAtomic(VS->getIndex());
    Expr *newValue = removeComplexOperands(VS->getValue());
    VectorSet *newVectorSet = new VectorSet(newVector, newIndex, newValue);
    newVectorSet->setType(VS->getType());
    return newVectorSet;
  }

  if (llvm::isa<VectorLength>(E)) {
    VectorLength *VL = llvm::cast<VectorLength>(E);
    Expr *newVector = removeComplexOperands(VL->getVector());
    VectorLength *newVectorLength = new VectorLength(newVector);
    newVectorLength->setType(VL->getType());
    return newVectorLength;
  }
  // Default: return as-is.
  return E;
}

// Public interface: transforms the AST of a program.
AST *removeComplexOperands(AST *Tree) {
  Program *P = llvm::dyn_cast<Program>(Tree) ;
  if (P && P->getDefinitions().empty()) {
    Expr *newE = removeComplexOperands(P->getExpr());
    newE->setType(P->getExpr()->getType());

    Program *newP = new Program(newE, P->getInfo());
    newP->setType(P->getType());
    return newP;
  }
  else{
    std::vector<Def *> newDefs;
    for (auto *D : P->getDefinitions()) {
      Expr *newBody = removeComplexOperands(D->getBody());
      newBody->setType(D->getBody()->getType());
      Def *newD = new Def(D->getName(), D->getParameters(),
                          D->getParameterTypes(), D->getReturnType(), newBody);
      newDefs.push_back(newD);
    }
    Expr *newE = removeComplexOperands(P->getExpr());
    newE->setType(P->getExpr()->getType());
    Program *newPD = new Program(newDefs, newE, P->getInfo());
    newPD->setType(P->getType());
    return newPD;
  }
  return Tree;
}
