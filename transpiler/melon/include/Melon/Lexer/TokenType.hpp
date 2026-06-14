#pragma once

namespace Melon
{

enum class TokenType
{

  // literals
  Identifier,
  String,
  Number,
  RawBlock,

  // punctuation
  LBrace,
  RBrace,

  LBracket,
  RBracket,

  LParen,
  RParen,

  Comma,
  Colon,
  ColonColon,
  Equal,

  // operators (conditional / logical / comparison)
  Bang,
  BangEqual,
  EqualEqual,
  AmpAmp,
  PipePipe,
  Less,
  Greater,
  LessEqual,
  GreaterEqual,

  // keywords
  KeywordProject,
  KeywordExecutable,
  KeywordStaticLibrary,
  KeywordSharedLibrary,
  KeywordPublic,
  KeywordPrivate,
  KeywordInterface,
  KeywordNamespace,
  KeywordRaw,
  KeywordIf,
  KeywordElse,
  KeywordOption,
  KeywordLet,
  KeywordMessage,
  KeywordInclude,
  KeywordFetchContent,
  KeywordPackage,
  KeywordTrue,
  KeywordFalse,
  KeywordAnd,
  KeywordOr,
  KeywordNot,

  // special
  EndOfFile,
  Invalid
};

}
