#include "llracket/Parser/Parser.h"
#include "llracket/AST/AST.h"
#include "llracket/Basic/Diagnostic.h"
#include "llracket/Lexer/Token.h"
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/Casting.h>
#include <llvm/Support/raw_ostream.h>

using namespace llracket;
using tok::TokenKind;

std::vector<Def *> Definitions;

AST *Parser::parse() {
  // Parse the main expression
  Expr *MainExpr = parseExpr();
  
  // Create the appropriate program type based on whether we have function definitions
  if (Definitions.empty()) {
    // No function definitions, use the regular Program
    Program *P = new Program(MainExpr);
    AST *Res = llvm::dyn_cast<AST>(P);
    expect(TokenKind::eof);
    return Res;
  } else {
    // We have function definitions, use the regular Program
    Program *P = new Program(Definitions, MainExpr);
    AST *Res = llvm::dyn_cast<AST>(P);
    expect(TokenKind::eof);
    return Res;
  }
}

Expr *Parser::parseExpr() {
  auto ErrorHandler = [this]() {
    Diags.report(Tok.getLocation(), diag::err_unexpected_token, Tok.getText());
    skipUntil(tok::r_paren);
    return nullptr;
  };

  if (Tok.is(TokenKind::integer_literal)) {
    Int *Ret = new Int(Tok.getText());
    advance();
    return Ret;
  }
  if(Tok.is(TokenKind::identifier)) {
    Var *Ret = new Var(Tok.getText());
    advance(); // Consume identifier
    return Ret;
  }

  // Handle boolean literals
  if (Tok.is(TokenKind::boolean_literal)) {
    Bool *Ret = new Bool(Tok.getText() == "#t");
    advance();
    return Ret;
  }

  if (!consume(TokenKind::l_paren)) {
    return ErrorHandler();
  }
  else {
    if (Tok.is(TokenKind::integer_literal)) {
      Int *Ret = new Int(Tok.getText());
      advance();
      return Ret;
    }
    if (Tok.is(TokenKind::identifier)) {
      Var *Ret = new Var(Tok.getText());
      advance(); // Consume identifier
      if (Tok.is(TokenKind::l_brack)) {
        return Ret;
      }
      Expr *func = Ret;
      std::vector<Expr *> args;
      while (!Tok.is(TokenKind::r_paren) && !Tok.is(TokenKind::eof)) {
        Expr *arg = parseExpr();
        if (!arg) {
          Diags.report(Tok.getLocation(), diag::err_unexpected_token);
          return nullptr;
        }
        args.push_back(arg);
      }
      if (!consume(TokenKind::r_paren)) {
        Diags.report(Tok.getLocation(), diag::err_expected_rparen);
        return nullptr;
      }
      return new Apply(func, args);
    }

    // Handle boolean literals
    if (Tok.is(TokenKind::boolean_literal)) {
      Bool *Ret = new Bool(Tok.getText() == "#t");
      advance();
      return Ret;
    }
  }

  // Handle if expressions
  if (Tok.is(TokenKind::kw_if)) {
    advance();
    Expr *E1 = parseExpr();
    Expr *E2 = parseExpr();
    Expr *E3 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new If(E1, E2, E3);
  }
  
  if (Tok.is(TokenKind::kw_not)) {
    advance();
    Expr *E1 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::kw_not, E1);
  }
  
  // Handle comparison operators and plus also added to reduce code redundancy
  if (Tok.is(TokenKind::eq) || Tok.is(TokenKind::lt) || Tok.is(TokenKind::le) ||
      Tok.is(TokenKind::gt) || Tok.is(TokenKind::ge) ||
      Tok.is(TokenKind::kw_and) || Tok.is(TokenKind::kw_or) ||
      Tok.is(TokenKind::plus)) {
    TokenKind OpKind = Tok.getKind();
    advance();
    Expr *E1 = parseExpr();
    Expr *E2 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(OpKind, E1, E2);
  }

  if (Tok.is(TokenKind::kw_let)) {
    advance(); // Consume 'let'

    if (!consume(TokenKind::l_paren)) {
      return ErrorHandler();
    }
    if (!consume(TokenKind::l_brack)) {
      return ErrorHandler();
    }
    if (!Tok.is(TokenKind::identifier)) {
      Diags.report(Tok.getLocation(), diag::err_expected_identifier);
      skipUntil(tok::r_paren);
      return nullptr;
    }

    Var *VarName = new Var(Tok.getText());
    advance(); // Consume identifier

    Expr *E1 = parseExpr();
    if (!consume(TokenKind::r_brack)) {
      Diags.report(Tok.getLocation(), diag::err_expected_rbrack);
      skipUntil(tok::r_paren);
      return nullptr;
    }
    if (!consume(TokenKind::r_paren)) {
      Diags.report(Tok.getLocation(), diag::err_expected_rparen);
      skipUntil(tok::r_paren);
      return nullptr;
    }

    Expr *E2 = parseExpr();
    if (!consume(TokenKind::r_paren)) {
      Diags.report(Tok.getLocation(), diag::err_expected_rparen);
      skipUntil(tok::r_paren);
      return nullptr;
    }

    return new Let(VarName, E1,E2);
  }

  if (Tok.is(TokenKind::read)) {
    advance();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::read);
  }

  if (Tok.is(TokenKind::minus)) {
    advance();

    Expr *E1 = parseExpr();

    if (Tok.is(TokenKind::r_paren)) {
      advance();
      return new Prim(TokenKind::minus, E1);
    }

    Expr *E2 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::minus, E1, E2);
  }

  if (Tok.is(TokenKind::kw_while)) {
  advance();

  Expr *Cond = parseExpr();
  if (Cond == nullptr) {
    Diags.report(Tok.getLocation(), diag::err_expected_cond_after_while);
    skipUntil(tok::r_paren);
    return nullptr;
  }

  Expr *Body = parseExpr();
  if (Body == nullptr) {
    Diags.report(Tok.getLocation(), diag::err_expected_body_after_cond_while);
    skipUntil(tok::r_paren);
    return nullptr;
  }

  if (!consume(TokenKind::r_paren))
    return ErrorHandler();
  return new While(Cond, Body);
  }

  if (Tok.is(TokenKind::kw_set)) {
    advance();
    if (!Tok.is(TokenKind::identifier)) {
      Diags.report(Tok.getLocation(), diag::err_expected_identifier_after_set);
      skipUntil(tok::r_paren);
      return nullptr;
    }

    Var *VarName = new Var(Tok.getText());
    advance(); // Consume identifier

    Expr *E1 = parseExpr();
    if (E1 == nullptr) {
      Diags.report(Tok.getLocation(), diag::err_expected_expr_after_set);
      skipUntil(tok::r_paren);
      return nullptr;
    }
    
    if (!consume(TokenKind::r_paren)) {
      Diags.report(Tok.getLocation(), diag::err_expected_rparen);
      skipUntil(tok::r_paren);
      return nullptr;
    }
    return new Set(VarName, E1);
  }

  if (Tok.is(TokenKind::kw_begin)) {
    advance();
    std::vector<Expr *> Exprs;
    do{
      Expr *E = parseExpr();
      if (E == nullptr) {
        Diags.report(Tok.getLocation(), diag::err_expected_expr_after_begin);
        skipUntil(tok::r_paren);
        return nullptr;
      }
      Exprs.push_back(E);
    }while (!Tok.is(TokenKind::r_paren));
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Begin(Exprs);
  }

  if (Tok.is(TokenKind::kw_void)) {
    Void *Ret = new Void();
    advance();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return Ret;
  }

  if (Tok.is(TokenKind::unknown)) {
    Diags.report(Tok.getLocation(), diag::err_unknown_token);
    skipUntil(tok::r_paren);
    return nullptr;
  }

  // Handle vector creation
if (Tok.is(TokenKind::kw_vector)) {
  advance(); // Consume 'vector'
  std::vector<Expr*> Elements;
  
  while (!Tok.is(TokenKind::r_paren)) {
    Expr* Element = parseExpr();
    if (Element == nullptr) {
      Diags.report(Tok.getLocation(), diag::err_expected_expr_in_vector);
      skipUntil(tok::r_paren);
      return nullptr;
    }

    // Check if the element is a 'read' expression
    if (auto *PrimExpr = llvm::dyn_cast<Prim>(Element)) {
      if (PrimExpr->getOp() == TokenKind::read) {
        Diags.report(Tok.getLocation(), diag::err_invalid_read_in_vector);
        skipUntil(tok::r_paren);
        return nullptr;
      }
    }

    Elements.push_back(Element);
  }
  
  if (!consume(TokenKind::r_paren))
    return ErrorHandler();
    
  return new Vector(Elements);
}

// Handle vector-ref
if (Tok.is(TokenKind::kw_vector_ref)) {
  advance(); // Consume 'vector-ref'
  
  Expr* VectorExpr = parseExpr();
  if (VectorExpr == nullptr) {
    Diags.report(Tok.getLocation(), diag::err_expected_vector_expr);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  Expr* IndexExpr = parseExpr();
  if (IndexExpr == nullptr || !llvm::isa<Int>(IndexExpr)) {
    Diags.report(Tok.getLocation(), diag::err_expected_index_expr);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  if (!consume(TokenKind::r_paren))
    return ErrorHandler();
    
  return new VectorRef(VectorExpr, IndexExpr);
}

// Handle vector-set!
if (Tok.is(TokenKind::kw_vector_set)) {
  advance(); // Consume 'vector-set!'
  
  Expr* VectorExpr = parseExpr();
  if (VectorExpr == nullptr) {
    Diags.report(Tok.getLocation(), diag::err_expected_vector_expr);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  Expr* IndexExpr = parseExpr();
  if (IndexExpr == nullptr || !llvm::isa<Int>(IndexExpr)) {
    Diags.report(Tok.getLocation(), diag::err_expected_index_expr);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  Expr* ValueExpr = parseExpr();
  if (ValueExpr == nullptr) {
    Diags.report(Tok.getLocation(), diag::err_expected_value_expr);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  if (!consume(TokenKind::r_paren))
    return ErrorHandler();
    
  return new VectorSet(VectorExpr, IndexExpr, ValueExpr);
}

// Handle vector-length
if (Tok.is(TokenKind::kw_vector_length)) {
  advance(); // Consume 'vector-length'
  
  Expr* VectorExpr = parseExpr();
  if (VectorExpr == nullptr) {
    Diags.report(Tok.getLocation(), diag::err_expected_vector_expr);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  if (!consume(TokenKind::r_paren))
    return ErrorHandler();
    
  return new VectorLength(VectorExpr);
}

if (Tok.is(TokenKind::kw_define)) {
    // advance(); // Consume '('
    
    // // Special forms already handled: if, let, begin, etc.
    
    // // If none of the special forms matched, this is a function application
    // Expr *Function = parseExpr();
    
    // std::vector<Expr*> Arguments;
    // while (!Tok.is(TokenKind::r_paren)) {
    //   Expr *Arg = parseExpr();
    //   if (Arg)
    //     Arguments.push_back(Arg);
    //   else
    //     return nullptr;
    // }
    
    // if (!consume(TokenKind::r_paren))
    //   return ErrorHandler();
    
    // return new Apply(Function, Arguments);

    Def *DefNode = parseDefinition();
    if (DefNode != nullptr) {
      Definitions.push_back(DefNode);
    }
    return parseExpr();
  }

  return ErrorHandler();
}

Def *Parser::parseDefinition() {
  if (!consume(TokenKind::kw_define))
    return nullptr;

  if (!consume(TokenKind::l_paren))
    return nullptr;

  // Parse function name
  if (!Tok.is(TokenKind::identifier)) {
    Diags.report(Tok.getLocation(), diag::err_expected_identifier);
    skipUntil(tok::r_paren);
    return nullptr;
  }
  
  Var *FuncName = new Var(Tok.getText());
  advance(); // Consume identifier
  
  // Parse parameters
  std::vector<Var*> Parameters;
  std::vector<SemaType*> ParameterTypes;
  
  while (Tok.is(TokenKind::l_brack)) {
    advance(); // Consume '['
    
    if (!Tok.is(TokenKind::identifier)) {
      Diags.report(Tok.getLocation(), diag::err_expected_identifier);
      skipUntil(tok::r_paren);
      return nullptr;
    }
    
    Var *Param = new Var(Tok.getText());
    Parameters.push_back(Param);
    advance(); // Consume identifier
    
    if (!consume(TokenKind::colon)) {
      Diags.report(Tok.getLocation(), diag::err_expected_colon);
      skipUntil(tok::r_paren);
      return nullptr;
    }
    
    // Parse parameter type
    SemaType* ParamType = parseType();
    ParameterTypes.push_back(ParamType);
    
    if (!consume(TokenKind::r_brack)) {
      Diags.report(Tok.getLocation(), diag::err_expected_rbrack);
      skipUntil(tok::r_paren);
      return nullptr;
    }
  }
  
  if (!consume(TokenKind::r_paren))
    return nullptr;
  
  if (!consume(TokenKind::colon)) {
    Diags.report(Tok.getLocation(), diag::err_expected_colon);
    return nullptr;
  }
  
  // Parse return type
  SemaType* ReturnType = parseType();
  
  // Parse function body
  Expr *Body = parseExpr();

  if (!consume(TokenKind::r_paren))
    return nullptr;
  return new Def(FuncName, Parameters, ParameterTypes, ReturnType, Body);
}

SemaType* Parser::parseType() {
  if (Tok.is(TokenKind::kw_Integer)) {
    advance(); // Consume 'Integer'
    return new BasicType(Type_INT);
  }
  else if (Tok.is(TokenKind::kw_Boolean)) {
    advance(); // Consume 'Boolean'
    return new BasicType(Type_BOOL);
  }
  else if (Tok.is(TokenKind::kw_Void)) {
    advance(); // Consume 'Void'
    return new BasicType(Type_VOID);
  }
  else if (Tok.is(TokenKind::l_paren)) {
    // Parse function type (param1 param2 ... -> return)
    advance(); // Consume '('
    
    if(!Tok.is(TokenKind::kw_Vector))
    {
      std::vector<SemaType*> ParamTypes;
    while (!Tok.is(TokenKind::arrow) && !Tok.is(TokenKind::r_paren)) {
      SemaType* Type = parseType();
      ParamTypes.push_back(Type);
    }
    
    if (!consume(TokenKind::arrow)) {
      Diags.report(Tok.getLocation(), diag::err_expected_arrow);
      return new BasicType(Type_ERROR);
    }
    
    // Parse the return type, but we can ignore the result as we're returning Type_FUNCTION
    SemaType* ReturnType = parseType(); // Just parse and consume, but don't store in an unused variable
    
    if (!consume(TokenKind::r_paren)) {
      Diags.report(Tok.getLocation(), diag::err_expected_rparen);
      return new BasicType(Type_ERROR);
    }
    
    return new FunctionType(ParamTypes, ReturnType);
    }
    else {
      advance(); // Consume 'Vector'
      std::vector<SemaType*> ElementTypes;
      while (!Tok.is(TokenKind::r_paren)) {
        SemaType* Type = parseType();
        ElementTypes.push_back(Type);
      }
      if (!consume(TokenKind::r_paren)) {
        Diags.report(Tok.getLocation(), diag::err_expected_rparen);
        return new VectorType(ElementTypes);
      }
      return new VectorType(ElementTypes);
    }
  }
  
  Diags.report(Tok.getLocation(), diag::err_unknown_type);
  advance(); // Consume the unknown type token to avoid infinite loops
  return new BasicType(Type_ERROR);
}