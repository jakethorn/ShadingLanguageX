//
// Created by jaket on 10/04/2026.
//

#ifndef MXSLC_BLOCKSTATEMENT_H
#define MXSLC_BLOCKSTATEMENT_H

#include "runtime/ModifierList.h"
#include "statements/Statement.h"

namespace mxslc::statements
{
    class BlockStatement final : public Statement
    {
    public:
        explicit BlockStatement(vector<StmtPtr> body, Token token = {});
        BlockStatement(ModifierList mods, vector<StmtPtr> body, bool scoped, Token token = {});

        StmtPtr monomorphize(const TypePtr& template_type) const override;

        bool is_comptime() const { return mods_.contains(TokenType::Comptime); }

        string to_string() const override;

    protected:
        void init() override;
        void execute_impl() const override;

    private:
        ModifierList mods_;
        vector<StmtPtr> body_;
        bool scoped_;
    };
}

#endif //MXSLC_BLOCKSTATEMENT_H
