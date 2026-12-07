#ifndef SNT_DIP_FUNCTIONS_HDF5_H
#define SNT_DIP_FUNCTIONS_HDF5_H

namespace snt::dip::hdf5 {
    /** Make the HDF5 function collection available to the loader.
     * The CMake adapter target handles this automatically. Explicitly call this
     * when linking static archives by hand. Functions still require load_functions("hdf5").
     */
    void enable_function_module();
} // namespace snt::dip::hdf5

#endif
