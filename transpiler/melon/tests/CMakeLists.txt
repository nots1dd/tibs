add_executable(melon_tests
    Lexer/Basic.cc
    Lexer/Boolean.cc
    Lexer/Strings.cc
    Lexer/Invalid.cc
    Lexer/Spans.cc
    Lexer/Comments.cc
    Lexer/Empty.cc
    Lexer/Punctuation.cc
    Lexer/EOF.cc
    Lexer/Multiline.cc
    Lexer/Fuzz.cc
    Lexer/Escapes.cc
    Lexer/Stress.cc
    Lexer/Robustness.cc
    Lexer/Operators.cc

    Parser/Basic.cc
    Parser/Boolean.cc
    Parser/Invalid.cc
    Parser/Blocks.cc
    Parser/Recovery.cc
    Parser/Robustness.cc
    Parser/Nested.cc
    Parser/InvalidIdentifier.cc
    Parser/NativeRaw.cc
    Parser/BuildDirectives.cc
    Parser/FetchContentInclude.cc
    Parser/ConditionalExpressions.cc

    AST/Array.cc
    AST/ArraySnapshot.cc
    AST/Boolean.cc
    AST/MultiPropertySnapshot.cc
    AST/Project.cc
    AST/Property.cc
    AST/Snapshot.cc
    AST/Spans.cc
    AST/Target.cc
    AST/Visitor.cc

    Sema/DuplicateTarget.cc
    Sema/UnresolvedIdentifier.cc
    Sema/Scope.cc
    Sema/SymbolTable.cc
    Sema/Namespace.cc
    Sema/InvalidArrayTypes.cc
    Sema/InvalidDependsType.cc
    Sema/NestedArrays.cc

    Diagnostics/Filter.cc

    Graph/CycleDetection.cc
    Graph/SelfDependency.cc
    Graph/RawBlockLowering.cc
    Graph/FetchContentInclude.cc
    Graph/GlobExpansion.cc

    Support/StringInterner.cc
    Support/RawBlockPreprocessor.cc
    Support/PipelineProfiler.cc
    Support/Glob.cc

    Backend/EmptySources.cc
    Backend/InvalidTargetName.cc
    Backend/ScopedTargetNames.cc
    Backend/NativeRawBlock.cc
    Backend/RawBlockLowering.cc
    Backend/BuildDirectives.cc
    Backend/FetchContentInclude.cc
    Backend/ConditionalOperators.cc
    Backend/StringInterpolation.cc
    Backend/Properties.cc
    Backend/NinjaEmission.cc
    Backend/NinjaValidation.cc
)

target_link_libraries(melon_tests
    PRIVATE
        melon_core
        melon_sanitizers
        Catch2::Catch2WithMain
)

include(CTest)
include(Catch)

catch_discover_tests(melon_tests)
