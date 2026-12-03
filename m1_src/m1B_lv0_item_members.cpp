#include <QtGlobal>
#include <QDebug>

#include <string.h>

#include <boost/filesystem.hpp>
#include <boost/filesystem/path.hpp>

#include <gtest/gtest.h>

#include "m1A_env.h"
#include "m1B_store.h"
#include "m1B_lv1_item.h"

Q_LOGGING_CATEGORY(g_cat_lv0_members, "lv0.members_access")

// ---------------------------------------------------------------------------------------------------------
// ----------------------------- M1Store::Item -------------------------------------------------------------
// ---------------------------------------------------------------------------------------------------------

//**************************************************************************************************************************
/** \defgroup ConstLv0 Constructors and member initialization
 *  \ingroup LV0
 *
 *  Constructors are not used except for tests. Normally Item_lv0 instances are initialized from within the mmap() area.
 *  Hence the importance of initializeMembers()
 *  @{
 */

/**
 * @brief Builds a stand-alone item from its ID, flags and type. Used only in tests.
 *
 * Sets the shared members, then calls initializeMembers_lv0() to reset the branch selected by p_flags.
 * @param p_item_id the item ID
 * @param p_flags primary flags. Their nature bits (ITEM_NATURE_MASK) select the union branch.
 * @param p_type item type. It must match the TYPE_IS_ITEM_ID bit of p_flags.
 */
M1Store::Item_lv0::Item_lv0(const ItemID p_item_id, const FlagField p_flags, const ItemType& p_type){
    initializeMembers_lv0(p_item_id, p_flags, p_type);
}

/**
 * @brief Sets up a freshly allocated item slot: writes the shared members, then resets its union branch.
 *
 * This is the real "constructor" for items living in the mmap() area.
 * @param p_item_id the item ID (= slot index in the items mmap() area)
 * @param p_flags primary flags. Their nature bits (ITEM_NATURE_MASK) select the union branch to initialize.
 * @param p_type item type. It must match the TYPE_IS_ITEM_ID bit of p_flags.
 */
void M1Store::Item_lv0::initializeMembers_lv0(const M1Store::ItemID p_item_id, const M1Store::FlagField p_flags, const M1Store::ItemType& p_type){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Item initialization p_id: 0x%1, p_flags: 0b%2, p_type: %3")
                      .arg(p_item_id, 16, 16, QLatin1Char('0'))   // %1
                      .arg(p_flags, 64, 2, QLatin1Char('0'))      // %2
                      .arg(p_type.dbgStringHr()))                 // %3

    m_item_id = p_item_id;
    m_flags = p_flags;
    m_type = p_type;
    initializeMembers_lv0();

    M1_FUNC_EXIT
}

/**
 * @brief Resets the union branch selected by the item's current nature (m_flags & ITEM_NATURE_MASK) to empty values.
 *
 * - All ItemID / StringID links → G_VOID_ITEM_ID
 * - Counters and extra flags → 0
 * - Local text → ""
 * - Full items only: creation and last-modification dates → now (ms since epoch)
 *
 * The shared members (ID, flags, type) are left unchanged. Also called by the lv1 flag setters when a flag change alters the item's nature.
 */
void M1Store::Item_lv0::initializeMembers_lv0(){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Initializing members ..."))

    if((m_flags & ITEM_NATURE_MASK) == FULL_EDGE){
        // full edge
        qCDebug(g_cat_lv0_members) << QString("Full Edge");
        p.e.f.m_flags_extra = 0;
        setCD2Now_lv0();
        setLMD2Now_lv0();
        p.e.f.m_v_origin = G_VOID_ITEM_ID;
        p.e.f.m_v_target = G_VOID_ITEM_ID;
        p.e.f.m_e_previous = G_VOID_ITEM_ID;
        p.e.f.m_e_next = G_VOID_ITEM_ID;
        p.e.f.m_e_reciprocal = G_VOID_ITEM_ID;
        p.e.f.m_first_edge = G_VOID_ITEM_ID;
        p.e.f.m_first_edge_special = G_VOID_ITEM_ID;
        p.e.f.m_incoming_edges = 0;
        p.e.f.m_text[0] = 0; // ""
    }
    else if((m_flags & ITEM_NATURE_MASK) == SIMPLE_EDGE){
        // simple edge
        qCDebug(g_cat_lv0_members) << QString("Simple Edge");
        p.e.s.m_e_next = G_VOID_ITEM_ID;
        p.e.s.m_e_previous = G_VOID_ITEM_ID;
        p.e.s.m_v_origin = G_VOID_ITEM_ID;
        p.e.s.m_string_id = G_VOID_ITEM_ID;
        p.e.s.m_text[0] = 0; // ""
    }
    else if((m_flags & ITEM_NATURE_MASK) == FULL_VERTEX){
        // full vertex
        qCDebug(g_cat_lv0_members) << QString("Full Vertex");
        setCD2Now_lv0();
        setLMD2Now_lv0();
        p.v.f.m_first_edge = G_VOID_ITEM_ID;
        p.v.f.m_auto_edge = G_VOID_ITEM_ID;
        p.v.f.m_first_edge_special = G_VOID_ITEM_ID;
        p.v.f.m_flags_extra = 0;
        p.v.f.m_incoming_edges = 0;
        p.v.f.m_search_string_id = G_VOID_ITEM_ID;
        p.v.f.m_string_id = G_VOID_ITEM_ID;
        p.v.f.m_text[0] = 0; // ""
    }
    else {
        // simple vertex (only case left)
        qCDebug(g_cat_lv0_members) << QString("Simple Vertex");
        p.v.s.m_search_string_id = G_VOID_ITEM_ID;
        p.v.s.m_text[0] = 0; // ""
    }

    M1_FUNC_EXIT
}
/** @} end group ConstLv0 */
//**************************************************************************************************************************

/**
 * @brief Gets this item's ID.
 * @return the item ID (= slot index in the items mmap() area)
 */
M1Store::ItemID M1Store::Item_lv0::item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Get Item ID: 0x%1").arg(m_item_id, 16, 16, QLatin1Char('0')))

    M1_FUNC_EXIT
    return m_item_id;
}

/**
 * @brief Overwrites the primary flag field, re-initializing the item if its nature changes.
 *
 * If the nature bits (ITEM_NATURE_MASK) differ from the old ones, or if p_force_init is true:
 * - every flag of p_flags except the nature bits is dropped (so TYPE_IS_ITEM_ID ends up cleared);
 * - m_type is reset to 4 empty special slots;
 * - the union branch for the new nature is reset by initializeMembers_lv0().
 *
 * m_item_id is never changed. Otherwise p_flags is stored as is.
 * @param p_flags the new flag field
 * @param p_force_init true to re-initialize even if the nature is unchanged (default false)
 */
void M1Store::Item_lv0::setFlags_lv0(const M1Store::FlagField p_flags, const bool p_force_init){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Setting flags to %1 (0b%2)").arg(p_flags).arg(p_flags, 64, 2, QLatin1Char('0')))

    M1Store::FlagField l_old_flags = m_flags;
    m_flags = p_flags;
    if( (((l_old_flags & ITEM_NATURE_MASK) ^ (m_flags & ITEM_NATURE_MASK)) > 0) || p_force_init ){
        // erase all other flags
        m_flags = m_flags & ITEM_NATURE_MASK;
        // initalize as 4 void special types (TYPE_IS_ITEM_ID has just been set to 0)
        m_type.initSpecials();
        // initialize other members
        initializeMembers_lv0();
    }

    M1_FUNC_EXIT
}
/**
 * @brief set a particular flag
 * @param p_flag the flag
 * @param p_force_init true -> force initialization of other fields
 */
void M1Store::Item_lv1::setFlag(const M1Store::FlagField p_flag, const bool p_force_init){
    M1_FUNC_ENTRY(g_cat_lv1_members, QString("Setting flag %1 (0b%2)").arg(p_flag).arg(p_flag, 64, 2, QLatin1Char('0')))
    Q_ASSERT_X(M1Store::Item_lv0::count_1_bits(p_flag) == 1,
               "M1Store::Item_lv0::setFlag(M1Store::FlagField, bool)",
               "p_flag must have exactly one bit set");

    M1Store::FlagField l_old_flags = flags();
    M1Store::FlagField l_flags = flags() | p_flag;
    setFlags_lv1(l_flags);
    if( (((l_old_flags & ITEM_NATURE_MASK) ^ (l_flags & ITEM_NATURE_MASK)) > 0) || p_force_init ){
        // erase all other flags
        l_flags = l_flags & ITEM_NATURE_MASK;
        setFlags_lv1(l_flags);
        // initalize as 4 void special types (TYPE_IS_ITEM_ID has just been set to 0)
        ItemType l_type; // calls l_type.initSpecials();
        setType_member_lv1(l_type);
        // initialize other members
        initializeMembers_lv1();
    }

    M1_FUNC_EXIT
}
/**
 * @brief unset a particular flag
 * @param p_flag the flag
 * @param p_force_init true -> force initialization of other fields
 */
void M1Store::Item_lv1::unSetFlag(const M1Store::FlagField p_flag, const bool p_force_init){
    M1_FUNC_ENTRY(g_cat_lv1_members, QString("Unsetting flag %1 (0b%2)").arg(p_flag).arg(p_flag, 64, 2, QLatin1Char('0')))
    Q_ASSERT_X(M1Store::Item_lv0::count_1_bits(p_flag) == 1,
               "M1Store::Item_lv0::unSetFlag(M1Store::FlagField, bool)",
               "p_flag must have exactly one bit set");

    M1Store::FlagField l_old_flags = flags();
    M1Store::FlagField l_flags = flags() & (~p_flag);
    setFlags_lv1(l_flags);
    if( (((l_old_flags & ITEM_NATURE_MASK) ^ (l_flags & ITEM_NATURE_MASK)) > 0) || p_force_init ){
        // erase all other flags
        l_flags = l_flags & ITEM_NATURE_MASK;
        setFlags_lv1(l_flags);
        // initalize as 4 void special types (TYPE_IS_ITEM_ID has just been set to 0)
        ItemType l_type; // calls l_type.initSpecials();
        setType_member_lv1(l_type);
        // initialize other members
        initializeMembers_lv1();
    }

    M1_FUNC_EXIT
}

/**
 * @brief Counts the bits set to 1 in a flag field.
 *
 * Used in debug asserts by the lv1 setFlag/unSetFlag/setFlagExtra/unSetFlagExtra to check that the flag argument has exactly one bit set.
 * @param p_flag the value to examine
 * @return the number of 1 bits in p_flag (0 to 64)
 */
unsigned short M1Store::Item_lv0::count_1_bits(const M1Store::FlagField p_flag){
    unsigned int l_ret = 0;
    M1Store::FlagField n = p_flag;
    while (n) {
        l_ret += n & 1;
        n >>= 1;
    }

    return l_ret;
}
/**
 * @brief Gets the primary flag field.
 *
 * Bits 0-1 hold the nature (ITEM_NATURE_MASK). The top 16 bits (48-63) hold the item's SpecialItemID when it is special (see specialItemId()).
 * @return the primary flag field
 */
M1Store::FlagField M1Store::Item_lv0::flags() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("get main flag field %1 (0b%2)").arg(m_flags).arg(m_flags, 64, 2, QLatin1Char('0')))

    M1_FUNC_EXIT
    return m_flags;
}

/**
 * @brief Store a SpecialItemID in the flags field
 * @param p_si_id the value to store
 */
void M1Store::Item_lv1::storeSpecialItemID(const SpecialItemID p_si_id){
    FlagField l_id_as_flags = p_si_id;
    l_id_as_flags = l_id_as_flags << 48;
    // this->setFlags_lv1( (flags() & 0x0000FFFFFFFFFFFF) | l_id_as_flags);
    this->setFlags_lv1( (flags() & (M1Env::SPECIAL_ITEM_ID_MASK ^ 0xFFFFFFFFFFFFFFFF)) | l_id_as_flags);
}
/**
 * @brief Gets the SpecialItemID stored in the top 16 bits (48-63) of the primary flag field (SPECIAL_ITEM_ID_MASK).
 *
 * Only meaningful for items with IS_SPECIAL set. The value is written by Item_lv1::storeSpecialItemID().
 * For a non-special item, the result is whatever those bits hold, normally 0. Since 0 is also a valid
 * SpecialItemID (the first special item created), callers must check IS_SPECIAL to tell the two cases apart.
 * The method does not return G_VOID_SI_ID for non-special items.
 * @return the SpecialItemID held in bits 48-63 of the primary flag field
 */
M1Env::SpecialItemID M1Store::Item_lv0::specialItemId(){
    return (flags() & M1Env::SPECIAL_ITEM_ID_MASK) >> 48;
}

//**************************************************************************************************************************
/** \defgroup IOT0 Type Setting and Testing (only from m_type)
 *  \ingroup LV0
 *
 *  Tests whether an item is of a type contained in the m_type field (4x SpecialItemID)
 *  @{
 */

/**
 * @brief Raw setter of the m_type member: overwrites all 8 bytes, whatever mode p_type is in.
 *
 * The method does not touch TYPE_IS_ITEM_ID in m_flags. The caller must keep that flag consistent with
 * the mode of p_type (ItemID or 4 SpecialItemIDs). It does not log the change to the archive. Call it
 * through Item_lv1::setType_member_lv1(), which records the before-image first.
 * @param p_type the ItemType to copy into m_type
 */
void M1Store::Item_lv0::setType_member_lv0(const ItemType& p_type){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Set m_type to %1").arg(p_type.dbgString()))
    m_type = p_type;
    M1_FUNC_EXIT
}

/**
 * @brief Gets the m_type member as stored, without checking its mode.
 *
 * Whether it holds one ItemID or 4 SpecialItemIDs depends on TYPE_IS_ITEM_ID in m_flags. For typed
 * access, use getType_si_id() or getType_item_id().
 * Warning: the reference is non-const and points into the mmap() area. Writing through it bypasses the
 * archive log. To change the type, use Item_lv1::setType_member_lv1() / setType_member_si_id() / setType_member_item_id().
 * @return a reference to this item's m_type member
 */
M1Store::ItemType& M1Store::Item_lv0::getType(){
    return m_type;
}

/**
 * @brief set one of the 4 special types
 * @param p_index index of the one to set (0 to 3)
 * @param p_type the new value
 */
void M1Store::Item_lv1::setType_member_si_id(const unsigned int p_index, const M1Store::SpecialItemID p_type){
    M1_FUNC_ENTRY(g_cat_lv1_members, QString("Set special type %1 to %2").arg(p_index).arg(p_type))
    Q_ASSERT(p_index < 4);

    ItemType l_type = this->getType();
    l_type.setSpecialType(p_index, p_type);
    setType_member_lv1(l_type);

    M1_FUNC_EXIT
}

/**
 * @brief Gets one of the 4 special type slots of m_type (Special mode).
 *
 * The method does not check TYPE_IS_ITEM_ID. If the item is in ItemID mode, the result is 16 bits of the type's ItemID.
 * An index of 4 or more triggers an assertion in debug builds.
 * @param p_index slot to read (0 to 3)
 * @return the SpecialItemID in that slot, or G_VOID_SI_ID if the slot is empty
 */
M1Store::SpecialItemID M1Store::Item_lv0::getType_si_id(const unsigned int p_index) const{
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("get special type %1 --> %2")
                                         .arg(p_index)
                                         .arg(m_type.getSpecialType(p_index))
                                         // .arg(M1Store::StorageStatic::getSpecialItemPointer(m_type.getSpecialType(p_index))->mnemonic())
                  )
    Q_ASSERT(p_index < 4);

    M1Store::SpecialItemID l_ret = m_type.getSpecialType(p_index);
    M1_FUNC_EXIT
        return l_ret;
}

/**
 * @brief Gets the type of this item as a single ItemID (ItemID mode).
 *
 * The method does not check TYPE_IS_ITEM_ID. If the item is in Special mode, the result is the 4 SpecialItemID slots read as one 64-bit value.
 * @return the ItemID of the vertex that is this item's type, or G_VOID_ITEM_ID if none was set
 */
M1Store::ItemID M1Store::Item_lv0::getType_item_id() const{
    M1Store::ItemID l_ret = m_type.getItemIDType();
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("get single ID type 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret))

    M1_FUNC_EXIT
        return l_ret;
}

/**
 * @brief set type as an ItemID
 * @param p_type the new type value
 */
void M1Store::Item_lv1::setType_member_item_id(const M1Store::ItemID p_type_item_id){
    M1_FUNC_ENTRY(g_cat_lv1_members, QString("Set Item ID type to 0x%1").arg(p_type_item_id, 16, 16, QLatin1Char('0')))

    ItemType l_type;
    l_type.setItemIDType(p_type_item_id);
    setType_member_lv1(l_type);

    M1_FUNC_EXIT
}

/**
 * @brief Tests whether this item's m_type is the given ItemID (ItemID mode only).
 *
 * Looks only at m_type: types held by TYPE_ edges are not considered (see Item_lv2::isOfType()).
 * Asserts in debug builds that TYPE_IS_ITEM_ID is set.
 * @param p_type_item_id the ItemID of the type vertex to test for
 * @return true if m_type holds p_type_item_id
 */
bool M1Store::Item_lv0::isOfType_member(const M1Store::ItemID p_type_item_id) const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Checking whether is of type (ItemID) 0x%1 ...").arg(p_type_item_id, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & TYPE_IS_ITEM_ID) > 0,
               "M1Store::Item_lv0::isOfType(M1Store::ItemID)",
               "requesting an ItemID type test while TYPE_IS_ITEM_ID is not set");

    bool l_ret = m_type.getItemIDType() == p_type_item_id;
    qCDebug(g_cat_lv0_members) << QString("--> %1").arg(l_ret);


    M1_FUNC_EXIT
    return l_ret;
}
/**
 * @brief Tests whether one of the 4 special type slots of m_type holds the given SpecialItemID (Special mode only).
 *
 * Looks only at m_type: types held by TYPE_ edges are not considered (see Item_lv2::isOfType()).
 * Asserts in debug builds that TYPE_IS_ITEM_ID is not set.
 * Warning: passing G_VOID_SI_ID returns true whenever at least one slot is empty.
 * @param p_type the SpecialItemID to test for
 * @return true if any of the 4 slots equals p_type
 */
bool M1Store::Item_lv0::isOfType_member(const M1Store::SpecialItemID p_type) const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Checking whether is of type (SpecialItemID) %1 ...").arg(p_type))
    Q_ASSERT_X((m_flags & TYPE_IS_ITEM_ID) == 0,
               "M1Store::Item_lv0::isOfType(M1Store::SpecialItemID)",
               "requesting a SpecialItemID type test while the proper flags are not set");

    bool l_ret = false;
    for(int i = 0; i<4; i++) l_ret = l_ret || (m_type.getSpecialType(i) == p_type);
    qCDebug(g_cat_lv0_members) << QString("--> %1").arg(l_ret);


    M1_FUNC_EXIT
    return l_ret;
}
/**
 * @brief Tests whether one of the 4 special type slots of m_type holds the special item with the given mnemonic (Special mode only).
 *
 * Converts the mnemonic to its SpecialItemID, then calls isOfType_member(SpecialItemID).
 * An unknown mnemonic triggers an assertion in debug builds and throws std::out_of_range in release builds.
 * @param p_mnemonic mnemonic of the special item to test for (e.g. "TEXT_")
 * @return true if any of the 4 slots holds that special item's SpecialItemID
 */
bool M1Store::Item_lv0::isOfType_member(const char* p_mnemonic) const{
    SpecialItem* pi = StorageStatic::getSpecialItemPointer(p_mnemonic);
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Checking whether is of type (mnemonic) %1 ...").arg(p_mnemonic))

    bool l_ret = M1Store::Item_lv0::isOfType_member(pi->specialId());
    M1_FUNC_EXIT
    return l_ret;
}
/** @} end group IOT0*/
//**************************************************************************************************************************

// ---------------------------------------------------------------------------------------------------------
// extra flag field access (not for simple items)
/**
 * @brief Overwrites the extra flag field (full items only).
 *
 * Writes p.v.f.m_flags_extra for a full vertex, or p.e.f.m_flags_extra for a full edge. Simple items have no
 * extra flag field: calling it on one triggers an assertion in debug builds. It does not log the change to the
 * archive. Call it through Item_lv1::setFlagsExtra_lv1(), which records the before-image first.
 * @param p_flags the new extra flag field
 */
void M1Store::Item_lv0::setFlagsExtra_lv0(const M1Store::FlagField p_flags){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Setting extra flag field to 0x%1 (0b%2)").arg(p_flags,0,16).arg(p_flags, 64, 2, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0,
               "M1Store::Item::setFlagsExtra()",
               "simple items do not have an extra flag field");

    if(m_flags & ITEM_IS_VERTEX)
        p.v.f.m_flags_extra = p_flags;
    else
        p.e.f.m_flags_extra = p_flags;

    M1_FUNC_EXIT
}
/**
 * @brief set a particular flag (in the extra field)
 * @param p_flag the flag
 * @param p_force_init
 */
void M1Store::Item_lv1::setFlagExtra(const M1Store::FlagField p_flag){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Setting flag %1 (0b%2)").arg(p_flag).arg(p_flag, 64, 2, QLatin1Char('0')))
    Q_ASSERT_X(M1Store::Item_lv0::count_1_bits(p_flag) == 1,
               "M1Store::Item_lv0::setFlagExtra(M1Store::FlagField)",
               "p_flag must have exactly one bit set");
    Q_ASSERT_X((flags() & ITEM_IS_SIMPLE) == 0,
               "M1Store::Item::setFlagExtra()",
               "simple items do not have an extra flag field");

    M1Store::FlagField l_flags = flagsExtra();
    l_flags = l_flags | p_flag;
    setFlagsExtra_lv1(l_flags);

    M1_FUNC_EXIT
}
/**
 * @brief unset a particular flag (in the extra field)
 * @param p_flag the flag
 * @param p_force_init
 */
void M1Store::Item_lv1::unSetFlagExtra(const M1Store::FlagField p_flag){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Setting flag %1 (0b%2)").arg(p_flag).arg(p_flag, 64, 2, QLatin1Char('0')))
    Q_ASSERT_X(M1Store::Item_lv0::count_1_bits(p_flag) == 1,
               "M1Store::Item_lv0::unSetFlagExtra(M1Store::FlagField)",
               "p_flag must have exactly one bit set");
    Q_ASSERT_X((flags() & ITEM_IS_SIMPLE) == 0,
               "M1Store::Item::unSetFlagExtra()",
               "simple items do not have an extra flag field");

    M1Store::FlagField l_flags = flagsExtra();
    l_flags = l_flags & (~p_flag);
    setFlagsExtra_lv1(l_flags);

    M1_FUNC_EXIT
}
/**
 * @brief Gets the extra flag field (full items only).
 *
 * Reads p.v.f.m_flags_extra for a full vertex, or p.e.f.m_flags_extra for a full edge. Simple items have no
 * extra flag field: calling it on one triggers an assertion in debug builds. In release builds it would read
 * whatever overlaps that field in the simple branch.
 * @return the extra flag field
 */
M1Store::FlagField M1Store::Item_lv0::flagsExtra() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting extra flag field ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0,
               "M1Store::Item::flagsExtra()",
               "simple items do not have an extra flag field");

    FlagField l_ret = 0;
    if(m_flags & ITEM_IS_VERTEX)
        l_ret = p.v.f.m_flags_extra;
    else
        l_ret = p.e.f.m_flags_extra;

    qCDebug(g_cat_lv0_members) << QString("--> %1 (0b%2)").arg(l_ret).arg(l_ret, 64, 2, QLatin1Char('0'));

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// edge origin access (only for edges)
/**
 * @brief Sets the origin of this edge (simple or full edges).
 *
 * Writes p.e.s.m_v_origin for a simple edge, or p.e.f.m_v_origin for a full edge. Calling it on a vertex
 * triggers an assertion in debug builds. It only stores the ID: it does not insert the edge into the origin's
 * edge ring, and it does not update any counter. It does not log the change to the archive. Call it through
 * Item_lv1::setOrigin_lv1(), which records the before-image first.
 * @param p_origin ItemID of the origin item
 */
void M1Store::Item_lv0::setOrigin_lv0(const M1Store::ItemID p_origin){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting m_v_origin to 0x%1").arg(p_origin, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_IS_VERTEX) == 0,
               "Item::setOrigin()",
               "accessing vOrigin on a vertex");

    if(m_flags & ITEM_IS_SIMPLE) p.e.s.m_v_origin = p_origin;
    else p.e.f.m_v_origin = p_origin;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the origin of this edge (simple or full edges).
 *
 * Reads p.e.s.m_v_origin for a simple edge, or p.e.f.m_v_origin for a full edge. Calling it on a vertex
 * triggers an assertion in debug builds.
 * @return ItemID of the origin item (G_VOID_ITEM_ID if not set)
 */
M1Store::ItemID M1Store::Item_lv0::origin_item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting m_v_origin ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_VERTEX) == 0, "Item::origin()",
               "accessing vOrigin on a vertex");

    ItemID l_ret;
    if(m_flags & ITEM_IS_SIMPLE) l_ret = p.e.s.m_v_origin;
    else l_ret =  p.e.f.m_v_origin;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// edge target access (only for full edges)
/**
 * @brief Sets the target of this edge (full edges only), and increments the target's incoming edges counter.
 *
 * Writes p.e.f.m_v_target. If the target is a full item (vertex or edge), its m_incoming_edges is increased by 1.
 * Simple targets have no counter and are left unchanged. The counter of a previous target is not decremented:
 * when re-targeting an existing edge, the caller must call Item_lv1::addIncomingEdges(-1) on the old target first
 * (as the merge code in m1B_lv2_item_linking.cpp does). Calling it on anything other than a full edge
 * triggers an assertion in debug builds.
 * It does not log the change to the archive. Call it through Item_lv1::setTarget_lv1(), which records the
 * before-images of both this edge and its target.
 * @param p_target ItemID of the target item
 */
void M1Store::Item_lv0::setTarget_lv0(const M1Store::ItemID p_target){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting m_v_target to 0x%1").arg(p_target, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == 0,
               "Item::setTarget(M1Store::ItemID)",
               "accessing the target of an item that is not a full edge");

    p.e.f.m_v_target = p_target;
    // increase target's incoming edges counter
    M1Store::Item_lv0* l_target_pointer = M1Store::StorageStatic::getItemPointer_lv1(p_target);
    if((l_target_pointer->flags() & ITEM_NATURE_MASK) == M1Env::FULL_EDGE || (l_target_pointer->flags() & ITEM_NATURE_MASK) == M1Env::FULL_VERTEX)
        l_target_pointer->setIncomingEdges_lv0(l_target_pointer->incomingEdges() + 1);

    M1_FUNC_EXIT
}
/**
 * @brief Gets the target of this edge (full edges only).
 *
 * Simple edges have no target. Calling it on anything other than a full edge triggers an assertion in debug builds.
 * @return ItemID of the target item (G_VOID_ITEM_ID if not set)
 */
M1Store::ItemID M1Store::Item_lv0::target_item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting m_v_target ..."))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == 0,
               "Item::target()",
               "accessing the target of an item that is not a full edge");

    ItemID l_ret = p.e.f.m_v_target;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// previous edge access (for edges)
/**
 * @brief Sets the previous edge in the origin's circular edge ring (simple or full edges).
 *
 * Writes p.e.s.m_e_previous for a simple edge, or p.e.f.m_e_previous for a full edge. Calling it on a vertex
 * triggers an assertion in debug builds. It only stores the link: keeping the ring consistent (the other
 * edge's next) is the caller's job. It does not log the change to the archive. Call it through
 * Item_lv1::setPrevious_lv1(), which records the before-image first.
 * @param p_previous ItemID of the previous edge (this edge's own ID if it is alone in its ring)
 */
void M1Store::Item_lv0::setPrevious_lv0(const M1Store::ItemID p_previous){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting previous edge to 0x%1").arg(p_previous, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_IS_VERTEX) == 0,
               "Item::setPrevious()",
               "accessing the previous edge on a vertex");

    if(m_flags & ITEM_IS_SIMPLE) p.e.s.m_e_previous = p_previous;
    else p.e.f.m_e_previous = p_previous;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the previous edge in the origin's circular edge ring (simple or full edges).
 *
 * Calling it on a vertex triggers an assertion in debug builds.
 * @return ItemID of the previous edge (this edge's own ID if it is alone in its ring)
 */
M1Store::ItemID M1Store::Item_lv0::previous_item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting previous edge ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_VERTEX) == 0,
               "Item::previous()",
               "accessing the previous edge on a vertex");

    ItemID l_ret;
    if(m_flags & ITEM_IS_SIMPLE) l_ret = p.e.s.m_e_previous;
    else l_ret = p.e.f.m_e_previous;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// next edge (for edges)
/**
 * @brief Sets the next edge in the origin's circular edge ring (simple or full edges).
 *
 * Writes p.e.s.m_e_next for a simple edge, or p.e.f.m_e_next for a full edge. Calling it on a vertex
 * triggers an assertion in debug builds. It only stores the link: keeping the ring consistent (the other
 * edge's previous) is the caller's job. It does not log the change to the archive. Call it through
 * Item_lv1::setNext_lv1(), which records the before-image first.
 * @param p_next ItemID of the next edge (this edge's own ID if it is alone in its ring)
 */
void M1Store::Item_lv0::setNext_lv0(const M1Store::ItemID p_next){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting next edge to 0x%1").arg(p_next, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_IS_VERTEX) == 0, "Item::setNext()", "accessing the next edge on a vertex");

    if(m_flags & ITEM_IS_SIMPLE) p.e.s.m_e_next = p_next;
    else p.e.f.m_e_next = p_next;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the next edge in the origin's circular edge ring (simple or full edges).
 *
 * Calling it on a vertex triggers an assertion in debug builds.
 * @return ItemID of the next edge (this edge's own ID if it is alone in its ring)
 */
M1Store::ItemID M1Store::Item_lv0::next_item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting next edge ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_VERTEX) == 0, "Item::next()", "accessing the next edge on a vertex");

    ItemID l_ret;
    if(m_flags & ITEM_IS_SIMPLE) l_ret = p.e.s.m_e_next;
    else l_ret = p.e.f.m_e_next;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// reciprocal (full edge only)
/**
 * @brief Sets the reciprocal of this edge (full edges only): the matching edge going from target to origin.
 *
 * Writes p.e.f.m_e_reciprocal. Calling it on anything other than a full edge triggers an assertion in debug
 * builds. It only stores the link: setting the reverse link on the reciprocal edge is the caller's job. It does
 * not log the change to the archive. Call it through Item_lv1::setReciprocal_lv1(), which records the before-image first.
 * @param p_reciprocal_item_id ItemID of the reciprocal edge (G_VOID_ITEM_ID for none)
 */
void M1Store::Item_lv0::setReciprocal_lv0(const M1Store::ItemID p_reciprocal_item_id){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting reciprocal edge to 0x%1").arg(p_reciprocal_item_id, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == 0, // == full edge
               "Item::setReciprocal()",
               "accessing the reciprocal of an item that is not a full edge");

    p.e.f.m_e_reciprocal = p_reciprocal_item_id;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the reciprocal of this edge (full edges only): the matching edge going from target to origin.
 *
 * Calling it on anything other than a full edge triggers an assertion in debug builds.
 * @return ItemID of the reciprocal edge, or G_VOID_ITEM_ID if there is none
 */
M1Store::ItemID M1Store::Item_lv0::reciprocal_item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting reciprocal edge ..."))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == 0,
               "Item::reciprocal()",
               "accessing the reciprocal of an item that is not a full edge");

    ItemID l_ret = p.e.f.m_e_reciprocal;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// first edge (not for simple items)
/**
 * @brief Sets the head of this item's ordinary edge ring (full vertices and full edges).
 *
 * Writes p.v.f.m_first_edge for a full vertex, or p.e.f.m_first_edge for a full edge. Simple items have no edge
 * ring: calling it on one triggers an assertion in debug builds. It only stores the ID: linking the edge into
 * the ring is the caller's job. It does not log the change to the archive. Call it through
 * Item_lv1::setFirstEdge_lv1(), which records the before-image first.
 * @param p_first_edge_item_id ItemID of the new head edge (G_VOID_ITEM_ID when the ring becomes empty)
 */
void M1Store::Item_lv0::setFirstEdge_lv0(const M1Store::ItemID p_first_edge_item_id){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting first edge to 0x%1").arg(p_first_edge_item_id, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::setFirstEdge()", "accessing the first edge on a non-full item");

    if(m_flags & ITEM_IS_VERTEX) p.v.f.m_first_edge = p_first_edge_item_id;
    else p.e.f.m_first_edge = p_first_edge_item_id;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the head of this item's ordinary edge ring (full vertices and full edges).
 *
 * Simple items have no edge ring: calling it on one triggers an assertion in debug builds.
 * @return ItemID of the first edge, or G_VOID_ITEM_ID if the ring is empty
 */
M1Store::ItemID M1Store::Item_lv0::firstEdge_item_id() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting first edge ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::FirstEdge()", "accessing the first edge on a non-full item");

    ItemID l_ret;
    if(m_flags & ITEM_IS_VERTEX) l_ret = p.v.f.m_first_edge;
    else l_ret = p.e.f.m_first_edge;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// auto edge (not for simple items)
/**
 * @brief Sets the AUTO edge of this full vertex: the self-looping edge (origin = target = this vertex) created by Item_lv2::defaultEdges().
 *
 * Writes p.v.f.m_auto_edge. Calling it on anything other than a full vertex triggers an assertion in debug builds.
 * The AUTO edge also sits in the ordinary edge ring. It separates ascending edges (above it) from descending
 * edges (below it). It does not log the change to the archive. Call it through Item_lv1::setAutoEdge_lv1(),
 * which records the before-image first.
 * @param p_auto_edge ItemID of the AUTO edge
 */
void M1Store::Item_lv0::setAutoEdge_lv0(const ItemID p_auto_edge){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting auto edge to 0x%1").arg(p_auto_edge, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == FULL_VERTEX, "Item::setAutoEdge()", "accessing the auto edge on a non-full vertex");

    p.v.f.m_auto_edge = p_auto_edge;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the AUTO edge of this full vertex: the self-looping edge created by Item_lv2::defaultEdges().
 *
 * Calling it on anything other than a full vertex triggers an assertion in debug builds.
 * @return ItemID of the AUTO edge, or G_VOID_ITEM_ID if none was created
 */
M1Store::ItemID M1Store::Item_lv0::autoEdge_item_id() const{
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting auto edge ..."))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == FULL_VERTEX, "Item::autoEdge_item_id()", "accessing the auto edge on a non-full vertex");

    ItemID l_ret;
    l_ret = p.v.f.m_auto_edge;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// first special edge (not for simples)
/**
 * @brief Sets the head of this item's special edge ring (full vertices and full edges).
 *
 * The special ring holds the edges whose type has SI_IS_SPECIAL_EDGE set, kept apart from the ordinary ring.
 * Writes p.v.f.m_first_edge_special for a full vertex, or p.e.f.m_first_edge_special for a full edge. Simple
 * items have no edge ring: calling it on one triggers an assertion in debug builds. It only stores the ID:
 * linking the edge into the ring is the caller's job. It does not log the change to the archive. Call it
 * through Item_lv1::setFirstEdgeSpecial_lv1(), which records the before-image first.
 * @param p_first_edge_special_item_id ItemID of the new head special edge (G_VOID_ITEM_ID when the ring becomes empty)
 */
void M1Store::Item_lv0::setFirstEdgeSpecial_lv0(const M1Store::ItemID p_first_edge_special_item_id){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting first special edge to 0x%1").arg(p_first_edge_special_item_id, 16, 16, QLatin1Char('0')))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::setFirstEdgeSpecial()", "accessing the special first edge on a non-full item");

    if(m_flags & ITEM_IS_VERTEX) p.v.f.m_first_edge_special = p_first_edge_special_item_id;
    else p.e.f.m_first_edge_special = p_first_edge_special_item_id;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the head of this item's special edge ring (full vertices and full edges).
 *
 * The special ring holds the edges whose type has SI_IS_SPECIAL_EDGE set. Simple items have no edge ring:
 * calling it on one triggers an assertion in debug builds.
 * @return ItemID of the first special edge, or G_VOID_ITEM_ID if the ring is empty
 */
M1Store::ItemID M1Store::Item_lv0::firstEdgeSpecial_item_id() const {
    M1_FUNC_ENTRY(g_cat_store, QString("Getting first special edge ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::firstEdgeSpecial()", "accessing the special first edge on a non-full item");

    ItemID l_ret;
    if(m_flags & ITEM_IS_VERTEX) l_ret = p.v.f.m_first_edge_special;
    else l_ret = p.e.f.m_first_edge_special;
    qCDebug(g_cat_lv0_members) << QString("--> 0x%1 %2").arg(l_ret, 16, 16, QLatin1Char('0')).arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// creation date (not for simples)
/**
 * @brief Sets the creation date of this full item (vertex or edge).
 *
 * Stored as milliseconds since the epoch in p.v.f.m_creation_date or p.e.f.m_creation_date. Simple items have
 * no dates: calling it on one triggers an assertion in debug builds. initializeMembers_lv0() already sets it to
 * the current time when the item is created (through setCD2Now_lv0()). It does not log the change to the archive. Call it through
 * Item_lv1::setCreationDate_lv1(), which records the before-image first.
 * @param p_date the creation date
 */
void M1Store::Item_lv0::setCreationDate_lv0(const QDateTime& p_date){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting creation date to %1").arg(p_date.toString("dd/MM/yyyy hh:mm:ss")))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::setCreationDate()", "accessing the creation date on a non-full item");

    if(m_flags & ITEM_IS_VERTEX) p.v.f.m_creation_date = p_date.toMSecsSinceEpoch();
    else p.e.f.m_creation_date = p_date.toMSecsSinceEpoch();

    M1_FUNC_EXIT
}
/**
 * @brief Sets the creation date of this full item (vertex or edge) to the current date and time.
 *
 * Shortcut for setCreationDate_lv0(QDateTime::currentDateTime()). Simple items have no dates: calling it on one
 * triggers an assertion in debug builds. It does not log the change to the archive. Call it through
 * Item_lv1::setCD2Now_lv1(), which records the before-image first.
 */
void M1Store::Item_lv0::setCD2Now_lv0(){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting creation date to now"))
    setCreationDate_lv0(QDateTime::currentDateTime());
    M1_FUNC_EXIT
}
/**
 * @brief Gets the creation date of this full item (vertex or edge).
 *
 * Simple items have no dates: calling it on one triggers an assertion in debug builds.
 * @return the creation date, converted from milliseconds since the epoch
 */
QDateTime M1Store::Item_lv0::creationDate() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting creation date ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::creationDate()", "accessing the creation date on a non-full item");

    QDateTime l_ret;
    if(m_flags & ITEM_IS_VERTEX) l_ret = QDateTime::fromMSecsSinceEpoch(p.v.f.m_creation_date);
    else l_ret = QDateTime::fromMSecsSinceEpoch(p.e.f.m_creation_date);
    qCDebug(g_cat_lv0_members) << QString("--> %1").arg(l_ret.toString("dd/MM/yyyy hh:mm:ss"));

    M1_FUNC_EXIT
    return l_ret;
}

// ---------------------------------------------------------------------------------------------------------
// last modification date (not for simples)
/**
 * @brief Sets the last modification date of this full item (vertex or edge).
 *
 * Stored as milliseconds since the epoch in p.v.f.m_lastmod_date or p.e.f.m_lastmod_date. Simple items have
 * no dates: calling it on one triggers an assertion in debug builds. It is not updated automatically when the
 * item changes. It does not log the change to the archive. Call it through Item_lv1::setLastmodDate_lv1(),
 * which records the before-image first.
 * @param p_date the last modification date
 */
void M1Store::Item_lv0::setLastmodDate_lv0(const QDateTime& p_date){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting last mod date to %1").arg(p_date.toString("dd/MM/yyyy hh:mm:ss")))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::setLastmodDate()", "accessing the lastmod date on a non-full item");

    if(m_flags & ITEM_IS_VERTEX) p.v.f.m_lastmod_date = p_date.toMSecsSinceEpoch();
    else p.e.f.m_lastmod_date = p_date.toMSecsSinceEpoch();

    M1_FUNC_EXIT
}
/**
 * @brief Sets the last modification date of this full item (vertex or edge) to the current date and time.
 *
 * Shortcut for setLastmodDate_lv0(QDateTime::currentDateTime()). Simple items have no dates: calling it on one
 * triggers an assertion in debug builds. It does not log the change to the archive. Call it through
 * Item_lv1::setLMD2Now_lv1(), which records the before-image first.
 */
void M1Store::Item_lv0::setLMD2Now_lv0(){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting last modification date to now"))
    setLastmodDate_lv0(QDateTime::currentDateTime());
    M1_FUNC_EXIT
}
/**
 * @brief Gets the last modification date of this full item (vertex or edge).
 *
 * Simple items have no dates: calling it on one triggers an assertion in debug builds.
 * @return the last modification date, converted from milliseconds since the epoch
 */
QDateTime M1Store::Item_lv0::lastmodDate() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting lastmod date ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item_lv0::lastmodDate()", "accessing the lastmod date on a non-full item");

    QDateTime l_ret;
    if(m_flags & ITEM_IS_VERTEX) l_ret = QDateTime::fromMSecsSinceEpoch(p.v.f.m_lastmod_date);
    else l_ret = QDateTime::fromMSecsSinceEpoch(p.e.f.m_lastmod_date);
    qCDebug(g_cat_lv0_members) << QString("--> %1").arg(l_ret.toString("dd/MM/yyyy hh:mm:ss"));

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief Gets the ID of this full vertex's label in the string store (full vertices only).
 *
 * The label goes to the string store only when it is too long for the local buffer p.v.f.m_text; otherwise
 * this field stays G_VOID_ITEM_ID. It is mainly used for debugging: use text() to read the label itself.
 * Calling it on anything other than a full vertex triggers an assertion in debug builds.
 * @return StringID of the label in the string store, or G_VOID_ITEM_ID if the label is stored locally
 */
M1Env::StringID M1Store::Item_lv0::string_id() const{
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting string id ..."))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == FULL_VERTEX, "Item_lv0::string_id()", "accessing the string id on a non-full vertex");
    StringID l_ret = p.v.f.m_string_id;
    M1_FUNC_EXIT
    return l_ret;
}
// ---------------------------------------------------------------------------------------------------------
// incoming edges count (not for simples)
/**
 * @brief Overwrites the incoming edges counter of this full item (vertex or edge).
 *
 * The counter is the number of full edges whose target is this item. setTarget_lv0() increments it.
 * Item_lv1::addIncomingEdges() adjusts it relatively, and is used with -1 when an edge is removed or re-targeted.
 * Simple items have no counter: calling it on one triggers an assertion in debug builds. It does not log the
 * change to the archive. Call it through Item_lv1::setIncomingEdges_lv1(), which records the before-image first.
 * @param p_incoming_edges the new count
 */
void M1Store::Item_lv0::setIncomingEdges_lv0(M1Store::ItemCounter p_incoming_edges){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting incoming edges count to %1").arg(p_incoming_edges))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::setIncomingEdges()", "accessing the incoming edges counter on a non-full item");

    if(m_flags & ITEM_IS_VERTEX) p.v.f.m_incoming_edges = p_incoming_edges;
    else p.e.f.m_incoming_edges = p_incoming_edges;

    M1_FUNC_EXIT
}
/**
 * @brief Gets the incoming edges counter of this full item (vertex or edge): the number of full edges whose target is this item.
 *
 * Simple items have no counter: calling it on one triggers an assertion in debug builds.
 * @return the number of incoming edges
 */
M1Store::ItemCounter M1Store::Item_lv0::incomingEdges() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Getting incoming edges count ..."))
    Q_ASSERT_X((m_flags & ITEM_IS_SIMPLE) == 0, "Item::incomingEdges()", "accessing the incoming edges counter on a non-full item");

    ItemCounter l_ret;
    if(m_flags & ITEM_IS_VERTEX) l_ret = p.v.f.m_incoming_edges;
    else l_ret = p.e.f.m_incoming_edges;
    qCDebug(g_cat_lv0_members) << QString("--> %1").arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}
/**
 * @brief increment incoming edge counter (only for full items)
 * @param p_add the increment
 */
void M1Store::Item_lv1::addIncomingEdges(M1Store::ItemCounter p_add){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("incrementing incoming edges by %1").arg(p_add))
    Q_ASSERT_X((flags() & ITEM_IS_SIMPLE) == 0, "Item::addIncomingEdges()", "accessing the incoming edges counter on a non-full item");

    M1Store::ItemCounter l_incoming_edges = incomingEdges();
    l_incoming_edges += p_add;
    setIncomingEdges_lv1(l_incoming_edges);
    // if(flags() & ITEM_IS_VERTEX) p.v.f.m_incoming_edges += p_add;
    // else p.e.f.m_incoming_edges += p_add;

    M1_FUNC_EXIT
}


//**************************************************************************************************************************
/** \defgroup TextLv0 Text setting and getting
 *  \ingroup LV0
 *
 *  Handles storing text in the local string member (m_text) or in the string table if too long for that
 *  @{
 */

/**
 * @brief Sets the text (label or field value) of this item, valid for all four natures.
 *
 * Where the text goes depends on the nature and on its UTF-8 length:
 * - Full vertex: stored locally in m_text if it fits (≤ FULL_VERTEX_TEXT_LEN-1 = 31 bytes), otherwise in the
 *   string store (m_string_id), with m_text cleared. Any previous string-store entry is freed first.
 *   An empty text clears both.
 * - Simple edge: same logic, with SIMPLE_EDGE_TEXT_LEN-1 = 63 bytes as the local limit.
 * - Full edge / simple vertex: local only (FULL_EDGE_TEXT_LEN-1 = 15 and SIMPLE_VERTEX_TEXT_LEN-1 = 95 bytes).
 *   Longer text triggers an assertion in debug builds. In release builds it is truncated at the byte limit,
 *   possibly in the middle of a UTF-8 sequence.
 *
 * ITEM_HAS_LOCAL_STRING in m_flags is set when the local buffer holds a non-empty text, and cleared otherwise.
 * It does not log the change to the archive. Call it through Item_lv1::setText_lv1(), which records the before-image first.
 * @param p_text the new text
 */
void M1Store::Item_lv0::setText_lv0(const QString& p_text){
    const QByteArray l_utf8 = p_text.toUtf8(); // encoded once, used by all branches below
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("setting text to [%1] (Utf8 len = %2)").arg(p_text).arg(l_utf8.length()))
    Q_ASSERT_X(((m_flags & ITEM_NATURE_MASK) == FULL_EDGE) ? (l_utf8.length() <= FULL_EDGE_TEXT_LEN-1) : true,
               "Item::setText()", "full edge --> length must be < FULL_EDGE_TEXT_LEN");
    // Q_ASSERT_X(((m_flags & ITEM_NATURE_MASK) == SIMPLE_EDGE) ? (l_utf8.length() <= SIMPLE_EDGE_TEXT_LEN-1) : true,
    //            "Item::setText()", "simple edge --> length must be < SIMPLE_EDGE_TEXT_LEN");
    Q_ASSERT_X(((m_flags & ITEM_NATURE_MASK) == SIMPLE_VERTEX) ? (l_utf8.length() <= SIMPLE_VERTEX_TEXT_LEN-1) : true,
               "Item::setText()", "simple vertex --> length must be < SIMPLE_VERTEX_TEXT_LEN");
    // for full vertices, the length can be arbitrary (goes into string table)

    if((m_flags & ITEM_NATURE_MASK) == FULL_VERTEX){
        // full vertex =============================
        if( p.v.f.m_string_id != G_VOID_ITEM_ID){
            // in all cases free string id if there is one
            M1Store::StorageStatic::freeString(p.v.f.m_string_id);
            p.v.f.m_string_id = G_VOID_ITEM_ID;
        }

        if(p_text.length() == 0){ // 0 length
            // unset ITEM_HAS_LOCAL_STRING
            m_flags = m_flags & (~ITEM_HAS_LOCAL_STRING);
            // truncate local string
            p.v.f.m_text[0] = 0;
        }
        else
            if(l_utf8.length() <= FULL_VERTEX_TEXT_LEN-1){ // 0 < length < FULL_VERTEX_TEXT_LEN-1
                qCDebug(g_cat_lv0_members) << QString("storing into local string");
                strncpy(p.v.f.m_text, l_utf8.constData(), FULL_VERTEX_TEXT_LEN); // strncpy() padds with \0
                p.v.f.m_text[m1_min(FULL_VERTEX_TEXT_LEN-1, l_utf8.length())] = 0; // to make sure
                // set ITEM_HAS_LOCAL_STRING
                m_flags = m_flags | ITEM_HAS_LOCAL_STRING;
            }
            else{ // length over FULL_VERTEX_TEXT_LEN-1
                qCDebug(g_cat_lv0_members) << QString("storing into LMDB string DB");
                // unset ITEM_HAS_LOCAL_STRING
                m_flags = m_flags & (~ITEM_HAS_LOCAL_STRING);
                // truncate local string
                p.v.f.m_text[0] = 0;
                // stores the string in the LMDB string db
                p.v.f.m_string_id = M1Store::StorageStatic::storeString(p_text);
            }
    }
    else
        if((m_flags & ITEM_NATURE_MASK) == SIMPLE_EDGE){
            // simple edge =============================
            if( p.e.s.m_string_id != G_VOID_ITEM_ID){
                // in all cases free string id if there is one
                M1Store::StorageStatic::freeString(p.e.s.m_string_id);
                p.e.s.m_string_id = G_VOID_ITEM_ID;
            }

            if(p_text.length() == 0){ // 0 length
                // unset ITEM_HAS_LOCAL_STRING
                m_flags = m_flags & (~ITEM_HAS_LOCAL_STRING);
                // truncate local string
                p.e.s.m_text[0] = 0;
            }
            else
                if(l_utf8.length() <= SIMPLE_EDGE_TEXT_LEN-1){ // 0 < length < SIMPLE_EDGE_TEXT_LEN-1
                    qCDebug(g_cat_lv0_members) << QString("storing into local string");
                    strncpy(p.e.s.m_text, l_utf8.constData(), SIMPLE_EDGE_TEXT_LEN); // strncpy() padds with \0
                    p.e.s.m_text[m1_min(SIMPLE_EDGE_TEXT_LEN-1, l_utf8.length())] = 0; // to make sure
                    // set ITEM_HAS_LOCAL_STRING
                    m_flags = m_flags | ITEM_HAS_LOCAL_STRING;
                }
                else{ // length over SIMPLE_EDGE_TEXT_LEN-1
                    qCDebug(g_cat_lv0_members) << QString("storing into LMDB string DB");
                    // unset ITEM_HAS_LOCAL_STRING
                    m_flags = m_flags & (~ITEM_HAS_LOCAL_STRING);
                    // truncate local string
                    p.e.s.m_text[0] = 0;
                    // stores the string in the LMDB string db
                    p.e.s.m_string_id = M1Store::StorageStatic::storeString(p_text);
                }
        }
        else{
            // not full vertex nor simple edge ===========
            if((m_flags & ITEM_NATURE_MASK) == FULL_EDGE){
                // full edge
                strncpy(p.e.f.m_text, l_utf8.constData(), FULL_EDGE_TEXT_LEN); // strncpy() padds with \0
                p.e.f.m_text[m1_min(FULL_EDGE_TEXT_LEN-1, l_utf8.length())] = 0; // to make sure
            }
            else{ // if((m_flags & ITEM_NATURE_MASK) == SIMPLE_VERTEX){
                // simple vertex (only choice left)
                strncpy(p.v.s.m_text, l_utf8.constData(), SIMPLE_VERTEX_TEXT_LEN);  // strncpy() padds with \0
                p.v.s.m_text[m1_min(SIMPLE_VERTEX_TEXT_LEN-1, l_utf8.length())] = 0; // to make sure
            }

            if(p_text.length() > 0) // set ITEM_HAS_LOCAL_STRING if string length > 0. Unset it otherwise
                m_flags = m_flags | ITEM_HAS_LOCAL_STRING;
            else
                m_flags = m_flags & (~ITEM_HAS_LOCAL_STRING);
        }

    qCDebug(g_cat_lv0_members) << QString("String Stored: %1").arg(text());
    M1_FUNC_EXIT
}
/**
 * @brief Gets the text (label or field value) of this item, valid for all four natures.
 *
 * Returns the local m_text when it holds the text (always the case for full edges and simple vertices).
 * Otherwise, for full vertices and simple edges, it returns the string-store entry (m_string_id), or "" if there is none.
 * Warning: the pointer is not owned by the caller. For a local text, it points into the mmap() area, and writing
 * through it bypasses the archive log. For a string-store text, it is the buffer returned by
 * StorageStatic::retrieveString(). Copy the result (e.g. into a QString) before calling anything that may
 * retrieve another string.
 * @return a \0-terminated UTF-8 C string; never nullptr
 */
char* M1Store::Item_lv0::text() const {
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("getting text ..."))
    // no condition. If no text available, return ""

    static char l_empty_string[1] = "";

    char* l_ret = nullptr;
    if((m_flags & ITEM_NATURE_MASK) == FULL_EDGE)
        // full edge
        l_ret = (char *)p.e.f.m_text;
    else if((m_flags & ITEM_NATURE_MASK) == SIMPLE_VERTEX)
        // simple vertex
        l_ret = (char *)p.v.s.m_text;
    else if((m_flags & ITEM_NATURE_MASK) == SIMPLE_EDGE)
        // simple edge
        if((m_flags & ITEM_HAS_LOCAL_STRING) > 0) l_ret = (char *)p.e.s.m_text;
        else
            if(p.e.s.m_string_id == G_VOID_ITEM_ID) l_ret = l_empty_string;
            else l_ret = M1Store::StorageStatic::retrieveString(p.e.s.m_string_id);
    else {
        // only possibility here: full vertex
        if((m_flags & ITEM_HAS_LOCAL_STRING) > 0) l_ret = (char *)p.v.f.m_text;
        else
            if(p.v.f.m_string_id == G_VOID_ITEM_ID) l_ret = l_empty_string;
            else l_ret = M1Store::StorageStatic::retrieveString(p.v.f.m_string_id);
    }
    qCDebug(g_cat_lv0_members) << QString("--> [%1]").arg(l_ret);

    M1_FUNC_EXIT
    return l_ret;
}
/**
 * @brief Gets the ID of this item's search string in the string store (full vertices only, without assertion).
 *
 * Unlike most lv0 getters, it does not assert on other natures: it returns G_VOID_ITEM_ID for them.
 * @return StringID of the search string, or G_VOID_ITEM_ID if the item is not a full vertex or has no search string
 */
M1Env::StringID M1Store::Item_lv0::searchString_id() const{
    return (m_flags & ITEM_NATURE_MASK) == FULL_VERTEX ? p.v.f.m_search_string_id : G_VOID_ITEM_ID;
}

/**
 * @brief Gets the search string of this full vertex: its label followed by its field values, " | " separated.
 *
 * Built and kept up to date by Item_lv2::updateSearchStringFromFields(). The string-store buffer is copied at
 * once, so the result stays valid after later string retrievals.
 * @return the search string, or an empty QString if the item is not a full vertex or has none
 */
QString M1Store::Item_lv0::searchString() const{
    StringID l_id = searchString_id();
    // retrieveString() returns a static buffer --> copied at once
    return l_id == G_VOID_ITEM_ID ? QString() : QString::fromUtf8(M1Store::StorageStatic::retrieveString(l_id));
}

/**
 * @brief Replaces the search string of this full vertex (full vertices only).
 *
 * Frees the previous string-store entry, if any. A non-empty p_search_string is then stored as a new entry, and
 * an empty one leaves the vertex without a search string. Calling it on anything other than a full vertex triggers
 * an assertion in debug builds. It does not log the change to the archive. Call it through
 * Item_lv1::setSearchString_lv1(), which records the before-image first.
 * @param p_search_string the new search string ("" to remove it)
 */
void M1Store::Item_lv0::setSearchString_lv0(const QString& p_search_string){
    M1_FUNC_ENTRY(g_cat_lv0_members, QString("Setting search string: %1").arg(p_search_string))
    Q_ASSERT_X((m_flags & ITEM_NATURE_MASK) == FULL_VERTEX, "Item_lv0::setSearchString_lv0()", "search strings are for full vertices only");
    if(p.v.f.m_search_string_id != G_VOID_ITEM_ID){
        M1Store::StorageStatic::freeString(p.v.f.m_search_string_id);
        p.v.f.m_search_string_id = G_VOID_ITEM_ID;
    }
    if(p_search_string.length() > 0) p.v.f.m_search_string_id = M1Store::StorageStatic::storeString(p_search_string);
    M1_FUNC_EXIT
}
/** @} end group TextLv0 */
//**************************************************************************************************************************

