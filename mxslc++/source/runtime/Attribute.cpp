//
// Created by jaket on 05/05/2026.
//

#include "runtime/Attribute.h"

#include "errors/compile_errors/AttributeError.h"

namespace mxslc::runtime
{
    Attribute Attribute::Uniform = Attribute{"uniform", "true"};

    void Attribute::add_to(const mx::ElementPtr& element) const
    {
        if (has_child())
        {
            if (element->getChild(child_) == nullptr)
                throw AttributeError{"Attribute could not be added because there is no child element with the name '" + child_ + "'."};
            element->getChild(child_)->setAttribute(name_, value_);
        }
        else
        {
            element->setAttribute(name_, value_);
        }
    }

    void Attribute::add_to(const mx::ElementPtr& element, const string& child_name) const
    {
        if (const mx::ElementPtr child = element->getChild(child_name))
            add_to(child);
    }

    string Attribute::to_string() const
    {
        const string name_string = name_ + (has_child() ? "." + child_ : "");
        return "@" + name_string + " \"" + value_ + "\"";
    }
}
