#ifndef MAT_MATERIAL_ATOM_H
#define MAT_MATERIAL_ATOM_H

#include <snt/exs/atom_base.h>
#include <snt/mat/settings.h>

namespace snt::mat {

    /** Material expression solver atom. */
    class MaterialAtom final : public exs::AtomBase<MaterialAtom, SubstanceMap> {
      public:
        MaterialAtom(const MaterialAtom& a) = default;
        MaterialAtom(SubstanceMap v) : AtomBase(std::move(v)) {};

        /** Create a scalar or substance component from a string. */
        static SubstanceMap from_string(const std::string& s, exs::BaseSettings* set = nullptr);

        /** Return a compact string representation. */
        std::string to_string() override;

        /** Merge substance maps. */
        void math_add(MaterialAtom* other) override;

        /** Multiply a substance map by a scalar amount. */
        void math_multiply(MaterialAtom* other) override;

      private:
        static bool is_scalar(const SubstanceMap& value);
    };

} // namespace snt::mat

#endif // MAT_MATERIAL_ATOM_H
