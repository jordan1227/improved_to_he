#pragma once

#include "../state.h"

template <typename _Object>
class CStatePoltergeistAttackHidden : public CState<_Object>
{
protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;
    using inherited::add_state;
    using inherited::current_substate;
    using inherited::get_state;
    using inherited::get_state_current;
    using inherited::object;
    using inherited::prev_substate;
    using inherited::select_state;

public:
    CStatePoltergeistAttackHidden(_Object* obj);
    virtual ~CStatePoltergeistAttackHidden() {}

    virtual void initialize();
    virtual void execute();
    virtual void remove_links(CObject* object) { inherited::remove_links(object); }
};

#include "poltergeist_state_attack_hidden_inline.h"
