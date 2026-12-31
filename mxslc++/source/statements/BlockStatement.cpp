//
// Created by jaket on 10/04/2026.
//

#include "statements/BlockStatement.h"

#include "runtime/Runtime.h"
#include "runtime/utils/monomorphize.h"
#include "statements/interface.h"

namespace mxslc::statements
{
    BlockStatement::BlockStatement(vector<StmtPtr> body, Token token)
        : BlockStatement{{}, std::move(body), false, std::move(token)} { }

    BlockStatement::BlockStatement(ModifierList mods, vector<StmtPtr> body, const bool scoped, Token token)
        : Statement{std::move(token)}, mods_{std::move(mods)}, body_{std::move(body)}, scoped_{scoped} { }

    StmtPtr BlockStatement::monomorphize(const TypePtr& template_type) const
    {
        vector<StmtPtr> body = runtime_utils::monomorphize(body_, template_type);
        return create_statement<BlockStatement>(mods_, std::move(body), scoped_, token_);
    }

    void BlockStatement::init()
    {
        mods_.validate(TokenType::Comptime);
    }

    void BlockStatement::execute_impl() const
    {
        if (scoped_)
            runtime().enter_scope("block");

        if (is_comptime())
            serializer().begin_comptime();

        for (const StmtPtr& stmt : body_)
            stmt->execute();

        if (is_comptime())
            serializer().end_comptime();

        if (scoped_)
            runtime().exit_scope("block");
    }

    string BlockStatement::to_string() const
    {
        return "{\n\t" + join(body_, "\n\t") + "\n}";
    }
}
