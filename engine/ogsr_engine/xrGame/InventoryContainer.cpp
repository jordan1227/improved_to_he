////////////////////////////////////////////////////////////////////////////
//	Module 		: inventory_container.cpp
//	Created 	: 12.11.2014
//  Modified 	: 12.12.2014
//	Author		: Alexander Petrov
//	Description : Mobile container class, based on inventory item
////////////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "Level.h"
#include "InventoryContainer.h"
#include "Artifact.h"
#include "InventoryOwner.h"
#include "Inventory.h"

CInventoryContainer::CInventoryContainer() : CCustomInventoryBox<CInventoryItemObject>() { open(); }

u32 CInventoryContainer::Cost() const
{
    SItemsInfo info;
    CalcItems(info);
    return info.cost + m_cost;
}

float CInventoryContainer::RadiationRestoreSpeed() const
{
    SItemsInfo info;
    CalcItems(info);

    return Core.Features.test(xrCore::Feature::objects_radioactive) ? (m_fRadiationRestoreSpeed + info.info[0]) : info.info[0];
}

float CInventoryContainer::Weight() const
{
    SItemsInfo info;
    CalcItems(info);
    return info.weight + m_weight;
}

u32 CInventoryContainer::CalcItems(SItemsInfo& info) const
{
    CObjectList& objs = Level().Objects;
    u32 result = 0;
    Memory.mem_fill(&info, 0, sizeof(info));

    for (auto it = m_items.begin(); it != m_items.end(); it++)
    {
        u16 id = *it;
        PIItem itm = smart_cast<PIItem>(objs.net_Find(id));
        if (itm)
        {
            result++;
            info.weight += itm->Weight();
            info.cost += itm->Cost();
            float rsp = itm->RadiationRestoreSpeed();
            info.info[0] += rsp > 0 ? rsp : 0; // нейтрализаторы радиации из рюкзака не работают (артефакты в т.ч.)
        }
    }

    return result;
}

bool CInventoryContainer::CanTrade() const
{
    if (!IsEmpty()) // продавать можно только пустым
        return false;
    return inherited::CanTrade();
}

DLL_Pure* CInventoryContainer::_construct() { return inherited::_construct(); }

BOOL CInventoryContainer::net_Spawn(CSE_Abstract* DC)
{
    BOOL res = inherited::net_Spawn(DC);
    if (cNameSect() == "shadow_inventory")
    {
        close();
        inherited::set_tip_text("st_pick_rucksack");
    }
    return res;
}
void CInventoryContainer::OnEvent(NET_Packet& P, u16 type)
{
    inherited::OnEvent(P, type);
    // if (GE_OWNERSHIP_TAKE == type)
    //	Msg("CInventoryContainer %s received object", Name());
    // if (GE_OWNERSHIP_REJECT == type)
    //	Msg("CInventoryContainer %s lost object", Name());

    switch (type)
    {
    case GE_OWNERSHIP_TAKE:
    case GE_TRANSFER_TAKE:
    case GE_OWNERSHIP_REJECT:
    case GE_TRANSFER_REJECT: UpdateHolderWeight(); break;
    }
}

// NLC: a bag's content changes the carried weight of whoever holds it. Moving an item from the holder
// into the bag is a reject (holder) followed by a take (bag), so the holder rebuilds its cached total
// before the item has arrived and would stay short by it.
void CInventoryContainer::UpdateHolderWeight()
{
    if (Level().is_removing_objects())
        return;

    // up the parents: a bag can sit inside another bag
    for (CObject* parent = H_Parent(); parent; parent = parent->H_Parent())
    {
        if (const auto owner = smart_cast<CInventoryOwner*>(parent))
        {
            owner->inventory().CalcTotalWeight();
            return;
        }
    }
}

void CInventoryContainer::close()
{
    m_opened = false;
    inherited::set_tip_text_default();
}

void CInventoryContainer::open()
{
    m_opened = true;
    inherited::set_tip_text("container_use");
}
