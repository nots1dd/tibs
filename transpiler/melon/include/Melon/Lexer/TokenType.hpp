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
  Equal,
  Dot,
  Plus,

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
  KeywordRaw,
  KeywordIf,
  KeywordElse,
  KeywordOption,
  KeywordLet,
  KeywordMessage,
  KeywordDependency,
  KeywordCheck,
  KeywordGenerate,
  KeywordTest,
  KeywordSubdir,
  KeywordInstallHeaders,
  KeywordInstallData,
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
