#ifndef SNT_C_PUQ_INTERNAL_H
#define SNT_C_PUQ_INTERNAL_H

#include <snt/c/puq.h>
#include <snt/puq/quantity.h>

struct snt_puq_quantity {
    snt::puq::Quantity value;
    explicit snt_puq_quantity(snt::puq::Quantity quantity) : value(std::move(quantity)) {}
};

#endif
