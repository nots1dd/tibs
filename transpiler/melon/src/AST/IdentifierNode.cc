#include <Melon/AST/IdentifierNode.hpp>

#include <Melon/AST/ASTVisitor.hpp>

namespace Melon
{

auto IdentifierNode::accept(ASTVisitor& visitor) -> void { visitor.visit_identifier(*this); }

} // namespace Melon
