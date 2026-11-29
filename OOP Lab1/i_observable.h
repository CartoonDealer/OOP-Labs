#pragma once
#include <vector>
#include <algorithm>
#include <iostream>
#include "i_observer.h"
#include "order_event.h"

class IObservable {
protected:
    std::vector<IObserver*> observers;

public:
    virtual ~IObservable() = default;

    bool subscribe(IObserver* observer) {
        if (std::find(observers.begin(), observers.end(), observer) == observers.end()) {
            observers.push_back(observer);
            return true;
        }
        return false;
    }

    bool unsubscribe(IObserver* observer) {
        auto it = std::find(observers.begin(), observers.end(), observer);
        if (it != observers.end()) {
            observers.erase(it);
            return true;
        }
        return false;
    }

    void notify(const OrderEvent& event) {
        auto observers_copy = observers;
        for (auto* observer : observers_copy) {
            if (std::find(observers.begin(), observers.end(), observer) != observers.end()) {
                observer->on_order_event(event);
            }
        }
    }
};