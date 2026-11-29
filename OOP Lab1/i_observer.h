#pragma once
#include "order_event.h"

class IObserver {
public:
    virtual ~IObserver() = default;
    virtual void on_order_event(const OrderEvent& event) = 0;
};