//
// Created by jaket on 02/01/2026.
//

#ifndef FENNEC_RUNTIME_H
#define FENNEC_RUNTIME_H

#include <MaterialXCore/Document.h>

#include "common.h"
#include "CompileOptions.h"
#include "serialize/Serializer.h"
#include "reflection/Reflection.h"

namespace mxslc
{
    struct CompileOptions;
}

namespace mxslc::runtime
{
    using reflection::Reflection;

    class Runtime
    {
    public:
        explicit Runtime(CompileOptions opts);

        static Runtime& create(CompileOptions opts);
        static Runtime& get();

        CompileOptions& compile_options() { return opts_; }
        mx::DocumentPtr materialx_library() { return mtlx_lib_; }
        Scope& scope();
        Serializer& serializer() { return serializer_; }
        Reflection& reflection() { return reflection_; }

        void enter_scope(string name = "");
        void enter_scope(FuncPtr func);
        void exit_scope(const string& name = "");

        VarPtr global(const string& name) const;

        void finalise();

    private:
        void add_materialx_library();
        void add_slx_library() const;
        void add_user_libraries() const;
        void check_unused_globals() const;

        CompileOptions opts_;
        mx::DocumentPtr mtlx_lib_;
        ScopePtr scope_;
        Serializer serializer_;
        Reflection reflection_;

        static unique_ptr<Runtime> instance_;
    };
}

#endif //FENNEC_RUNTIME_H
