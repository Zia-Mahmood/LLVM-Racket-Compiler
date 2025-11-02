#include "llracket/Lexer/Lexer.h"

namespace charinfo {
LLVM_READNONE inline static bool isWhitespace(char c) {
  return c == ' ' || c == '\t' || c == '\f' || c == '\v' || c == '\r' || c == '\n';
}
LLVM_READNONE inline static bool isDigit(char c) {
  return c >= '0' && c <= '9';
}
LLVM_READNONE inline static bool isLetter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
LLVM_READNONE inline static bool isAlphanumeric(char c) {
  return isLetter(c) || isDigit(c);
}
LLVM_READNONE inline static bool isAlphanumeric_(char c) {
  return isAlphanumeric(c) || c == '_';
}
LLVM_READNONE inline static bool isAlphanumericdash(char c) {
  return isAlphanumeric_(c) || c == '-' || c=='!';
}
} // namespace charinfo

void Lexer::next(Token &token) {
  while (*BufferPtr && charinfo::isWhitespace(*BufferPtr))
    ++BufferPtr;

  if (!*BufferPtr) {
    token.Kind = TokenKind::eof;
    return;
  }

  // Check for boolean literals
  if(*BufferPtr == '#' && (*(BufferPtr + 1) == 't' || *(BufferPtr + 1) == 'f')) {
    formToken(token, BufferPtr + 2, TokenKind::boolean_literal);
    return;
  }

  // Check for eq?
  if(*BufferPtr == 'e' && *(BufferPtr + 1) == 'q' && *(BufferPtr + 2) == '?') {
    formToken(token, BufferPtr + 3, TokenKind::eq);
    return;
  }

  // Check for set!
  if(*BufferPtr == 's' && *(BufferPtr + 1) == 'e' && *(BufferPtr + 2) == 't' && *(BufferPtr + 3) == '!') {
    formToken(token, BufferPtr + 4, TokenKind::kw_set);
    return;
  }

  if (charinfo::isDigit(*BufferPtr)) {
    const char *End = BufferPtr + 1;
    while (charinfo::isDigit(*End))
      ++End;
    formToken(token, End, TokenKind::integer_literal);
    return;
  }

  if (charinfo::isLetter(*BufferPtr)) {
    const char *End = BufferPtr + 1;
    while (charinfo::isAlphanumericdash(*End))
      ++End;

    llvm::StringRef Text(BufferPtr, End - BufferPtr);
    if (Text == "read") {
      formToken(token, End, TokenKind::read);
      return;
    }
    // Check if it is a keyword
    if (Text == "let") {
      formToken(token, End, TokenKind::kw_let);
      return;
    }

    if (Text == "if") {
      formToken(token, End, TokenKind::kw_if);
      return;
    }

    if (Text == "and") {
      formToken(token, End, TokenKind::kw_and);
      return;
    }

    if (Text == "or") {
      formToken(token, End, TokenKind::kw_or);
      return;
    }

    if (Text == "not") {
      formToken(token, End, TokenKind::kw_not);
      return;
    }

    if (Text == "while") {
      formToken(token, End, TokenKind::kw_while);
      return;
    }

    if (Text == "begin") {
      formToken(token, End, TokenKind::kw_begin);
      return;
    }

    if (Text == "void") {
      formToken(token, End, TokenKind::kw_void);
      return;
    }

    if (Text == "vector") {
      formToken(token, End, TokenKind::kw_vector);
      return;
    }

    if (Text == "vector-ref") {
      formToken(token, End, TokenKind::kw_vector_ref);
      return;
    }

    if (Text == "vector-set!") {
      formToken(token, End, TokenKind::kw_vector_set);
      return;
    }

    if (Text == "vector-length") {
      formToken(token, End, TokenKind::kw_vector_length);
      return;
    }

    if (Text == "define") {
    formToken(token, End, TokenKind::kw_define);
    return;
  }
  if (Text == "Integer") {
    formToken(token, End, TokenKind::kw_Integer);
    return;
  }
  if (Text == "Boolean") {
    formToken(token, End, TokenKind::kw_Boolean);
    return;
  }
  if (Text == "Void") {
    formToken(token, End, TokenKind::kw_Void);
    return;
  }
  if (Text == "Vector") {
    formToken(token, End, TokenKind::kw_Vector);
    return;
  }

    const char *checkEnd = BufferPtr + 1;
    while (charinfo::isAlphanumeric_(*checkEnd)) {
      ++checkEnd;
    }

    if (checkEnd != End) {
      Diags.report(getLoc(), diag:: err_invalid_identifier, Text);
      formToken(token, checkEnd, TokenKind::unknown);
      return;
    }
    // Identifier
    formToken(token, End, TokenKind::identifier);
    return;
  }


  switch (*BufferPtr) {
#define CASE(ch, tok)                                                          \
  case ch:                                                                     \
    formToken(token, BufferPtr + 1, TokenKind::tok);                           \
    break;

    CASE('+', plus)
    CASE('(', l_paren)
    CASE(')', r_paren)
    CASE('[', l_brack)
    CASE(']', r_brack)

  case '<':
      if (*(BufferPtr + 1) == '=') {
          formToken(token, BufferPtr + 2, TokenKind::le);
      } else {
          formToken(token, BufferPtr + 1, TokenKind::lt);
      }
      break;

  case '>':
      if (*(BufferPtr + 1) == '=') {
          formToken(token, BufferPtr + 2, TokenKind::ge);
      } else {
          formToken(token, BufferPtr + 1, TokenKind::gt);
      }
      break;
  
  case ':':
      formToken(token, BufferPtr + 1, TokenKind::colon);
      break;
      
    case '-':
      if (*(BufferPtr + 1) == '>') {
        formToken(token, BufferPtr + 2, TokenKind::arrow);
      } else {
        formToken(token, BufferPtr + 1, TokenKind::minus);
      }
      break;

#undef CASE
  default:
      Diags.report(getLoc(), diag::err_unknown_token, *BufferPtr);
      formToken(token, BufferPtr + 1, TokenKind::unknown);
      break;
  }
}

void Lexer::formToken(Token &Tok, const char *TokEnd, TokenKind Kind) {
  Tok.Kind = Kind;
  Tok.Text = StringRef(BufferPtr, TokEnd - BufferPtr);
  BufferPtr = TokEnd;
}
