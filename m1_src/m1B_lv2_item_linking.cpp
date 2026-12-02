#include "m1A_env.h"
#include "m1B_lv2_iterators.h"
#include "m1B_store.h"
#include "m1B_graph_init.h"

#include <QSet>

/******************************************/
/** \defgroup LITO linking items with edges
 *  \ingroup LV2
 *
 * The new edge is positioned below p_edge_above if this parameter is provided or at the top if p_at_top is set.
 * In case of conflict between these 2 parameters, p_edge_above is given preference.
 *
 * If p_edge_above is not provided (= nullptr), the new edge is positioned below
 * the auto edge (if there is one and the origin is a full vertex)
 * or at the top of the apropriate ring otherwise.
 *
 * If p_edge_above is provided, and both the new edge and p_edge_above have a reciprocal edge, then the reciprocal of the new edge
 * will be positionned below the reciprocal of p_edge_above, unless p_at_top is set, in which case, it will be positioned at the
 * top of the appropriate ring of the target element.
 *
 * @{
 */

/**
 * @brief M1Store::Item_lv2::linkTo
 * @param p_target
 * @param p_edge_type
 * @param p_where
 * @param p_where_reciprocal
 * @param p_edge_above
 * @return
 */
M1Store::Item_lv2* M1Store::Item_lv2::linkTo(
    Item_lv2* p_target,
    const SpecialItemID p_edge_type,
    const InsertionPoint p_where,
    const InsertionPoint p_where_reciprocal,
    Item_lv2* p_edge_above)
{
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("{%3} link to: {%1} [%2]")
                      .arg(p_target->dbgShort())
                      .arg(M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->mnemonic())
                      .arg(this->dbgShort()))
    // cannot link simple items to anything
    Q_ASSERT_X(this->isFullVertex() || this->isFullEdge(), "Item_lv2::linkTo()", "cannot link simple vertices or edges to anything");

    // the new edge from this item to the target
    M1Store::Item_lv2* l_new_edge =
        getNew(FULL_EDGE, M1Store::ItemType(p_edge_type));
    l_new_edge->setTarget_lv1(p_target->item_id());
    l_new_edge->setOrigin_lv1(this->item_id());

    // creation of a reciprocal edge if necessary
    if(M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->flags() & SI_HAS_RECIPROCAL){
        // the reciprocal edge
        SpecialItemID l_reciprocal_type_si_id = M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->reciprocalSpecialId();
        M1Store::Item_lv2* l_new_edge_reciprocal =
            getNew(FULL_EDGE, M1Store::ItemType(l_reciprocal_type_si_id));
        l_new_edge_reciprocal->setOrigin_lv1(p_target->item_id());
        l_new_edge_reciprocal->setTarget_lv1(this->item_id());

        // mutual reciprocal hook-up of the 2 edges
        l_new_edge->setReciprocal_lv1(l_new_edge_reciprocal->item_id());
        l_new_edge_reciprocal->setReciprocal_lv1(l_new_edge->item_id());

        qCDebug(g_cat_lv2_members) << QString("Reciprocal edge created: %1 --> %2")
                                          .arg(l_new_edge->dbgTypeShort())
                                          .arg(l_new_edge_reciprocal->dbgTypeShort());

        // it is IMPOSSIBLE to automatically determine a "reciprocal edge above" from p_where alone.
        // Therefore p_where_reciprocal is used, but it can also be overridden if the special item flag
        // SI_INSERT_AT_TOP of the reciprocal type is set
        InsertionPoint l_where_reciprocal =
            M1Store::StorageStatic::getSpecialItemPointer(l_reciprocal_type_si_id)->flags() & M1Env::SI_INSERT_AT_TOP ? InsertionPoint::at_top : p_where_reciprocal;

        p_target->installFullEdge_2(
            l_new_edge_reciprocal,
            l_reciprocal_type_si_id,
            l_where_reciprocal,
            nullptr // no edge above
        );
    }
    // insert the direct edge into one of the edge rings (special or ordinary) of this item
    this->installFullEdge_2(l_new_edge, p_edge_type, p_where, p_edge_above);

    qCDebug(g_cat_lv2_members) << QString("Returning new edge: %1").arg(l_new_edge->dbgShort());
    M1_FUNC_EXIT
        return l_new_edge;
}

/**
 * @brief M1Store::Item_lv2::installFullEdge_2
 * @param p_new_edge
 * @param p_edge_type
 * @param p_where
 * @param p_edge_above
 */
void M1Store::Item_lv2::installFullEdge_2(Item_lv2* p_new_edge, const SpecialItemID p_edge_type, const InsertionPoint p_where, Item_lv2* p_edge_above){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("{%3} adding full edge [%1] where? %2")
                      .arg(p_new_edge->dbgShort())
                      // .arg(p_where)
                      .arg(this->dbgShort()))

    // cannot link simple items to anything
    Q_ASSERT_X(this->isFullVertex() || this->isFullEdge(),
               "Item_lv2::installFullEdge()", "Cannot add an edge to a simple edge or vertex");

    // determine in which ring the edge is to be inserted
    bool l_edge_is_special =
        (p_where == InsertionPoint::special_override) ||
        (p_edge_type == G_VOID_SI_ID ? false : (M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->flags() & SI_IS_SPECIAL_EDGE) > 0);

    ItemID l_first_edge_id = l_edge_is_special ? this->firstEdgeSpecial_item_id() : this->firstEdge_item_id();

    // indicates whether the new edge is inserted at the top of the ring,
    // and must therefore take the place of the first edge (of the relevant ring) --> see "at top" if-block below
    bool l_at_top = false;

    if(p_where == InsertionPoint::below_specified){
        // to be installed below a specified edge
        qCDebug(g_cat_lv2_members) << QString("[%1] Edge above was provided").arg(this->dbgShort());
        Q_ASSERT_X(p_edge_above != nullptr,
                   "Item_lv2::installFullEdge_2()", "No Edge Apove provided while p_where == InsertionPoint::below_specified");
        Q_ASSERT_X(l_first_edge_id != G_VOID_ITEM_ID,
                   "Item_lv2::installFullEdge()", "Cannot install an edge into an empty ring if edge above provided");
        Q_ASSERT_X(M1Env::SKIP_HEAVY_CHECKING || this->edgeBelongs(p_edge_above, l_edge_is_special),
                   "Item_lv2::installFullEdge()",
                   "the given edge above does not belong to this ring");

        l_at_top = false; // just to be sure

        insertEdgeBelow(p_new_edge, p_edge_above);
    }
    else {
        // no edge above provided
        qCDebug(g_cat_lv2_members) << QString("No edge above provided, relying on p_where");

        if(l_first_edge_id == G_VOID_ITEM_ID){
            // case in which this item does not have any edge yet (in the relevant ring)
            qCDebug(g_cat_lv2_members) << QString("inserting in empty edge ring");
            // nothing to do here the "at top" if-block below will take care of linking the new edge to this
            l_at_top = true;
        }
        else{
            // determine DEFAULT edge above based on p_where
            M1Store::Item_lv2* l_edge_above;

            if(p_where == InsertionPoint::at_top ||
                p_where == InsertionPoint::at_bottom ||
                p_where == InsertionPoint::special_override ||
                p_where == InsertionPoint::at_bottom_force_special){

                l_edge_above = this->getExisting(l_first_edge_id)->get_previous_lv2();
                // by default, if the edge will be placed in the special edge ring, the edge is inserted at top (unless at_bottom_force_special)
                l_at_top = (p_where == InsertionPoint::at_top || (l_edge_is_special && p_where != InsertionPoint::at_bottom_force_special));
            }
            else if(p_where == InsertionPoint::below_auto){
                Q_ASSERT_X(this->isFullVertex(), // must be a full VERTEX to have an AUTO edge
                           "Item_lv2::installFullEdge_2()", "p_where == below_auto on a non-vertex");

                l_edge_above = p_new_edge->getOrigin_lv2()->getAutoEdge_lv2();
                l_at_top = false; // just to be sure
            }
            else throw M1Env::M1Exception("Wrong p_where value", 0);

            qCDebug(g_cat_lv2_members) << QString("l_at_top before insetion: %1").arg(l_at_top);
            insertEdgeBelow(p_new_edge, l_edge_above);
        }
    }

    // "at top" if-block
    if(l_at_top){
        qCDebug(g_cat_lv2_members) << QString("Set the new edge as first edge");
        // id of the new edge
        ItemID l_new_edge_id = p_new_edge->item_id();

        // the edge becomes the new first edge of the appropriate ring
        if(l_edge_is_special)
            // add to the special edge ring
            this->setFirstEdgeSpecial_lv1(l_new_edge_id);
        else
            // add to the ordinary edge ring
            this->setFirstEdge_lv1(l_new_edge_id);
    }

    qCDebug(g_cat_lv2_constructors) << QString("%1 Installed").arg(p_new_edge->dbgShort());
    M1_FUNC_EXIT
}

M1Store::Item_lv2* M1Store::Item_lv2::linkTo(
    M1Store::Item_lv2* p_target,
    const char* p_mnemonic,
    const InsertionPoint p_where,
    const InsertionPoint p_where_reciprocal,
    Item_lv2* p_edge_above){

    return linkTo(p_target, StorageStatic::getSpecialItemPointer(p_mnemonic)->specialId(), p_where, p_where_reciprocal, p_edge_above);
}

/**
 * @brief link an item to another
 *
 * If p_edge_above = nullptr, the edge is positioned below the auto edge (if there is one)
 * or at the top of the apropriate ring otherwise.
 *
 * @param p_target the target (as an ItemWrapper)
 * @param p_type_edge the edge type (as a SpecialItemID)
 * @param p_edge_above edge below which the new edge is to be inserted.
 * @param p_at_top if true, inser tnew edge  at top of relevant ring
 * @return the new edge (Item_lv2*)
 */
M1Store::Item_lv2* M1Store::Item_lv2::linkTo(Item_lv2* p_target, const SpecialItemID p_type_edge, Item_lv2* p_edge_above, bool p_at_top){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("{%3} link to: {%1} [%2]")
                      .arg(p_target->dbgShort())
                      .arg(M1Store::StorageStatic::getSpecialItemPointer(p_type_edge)->mnemonic())
                      .arg(this->dbgShort()))
    // cannot link simple items to anything
    Q_ASSERT_X(isFullVertex() || isFullEdge(), "Item_lv2::linkTo()", "cannot link simple vertices or edges to anything");

    // the new edge from this item to the target
    M1Store::Item_lv2* l_new_edge =
        getNew(FULL_EDGE, M1Store::ItemType(p_type_edge));
    l_new_edge->setTarget_lv1(p_target->item_id());
    l_new_edge->setOrigin_lv1(this->item_id());

    // creation of a reciprocal edge if necessary
    if(M1Store::StorageStatic::getSpecialItemPointer(p_type_edge)->flags() & SI_HAS_RECIPROCAL){
        // the reciprocal edge
        SpecialItemID l_reciprocal_type_si_id = M1Store::StorageStatic::getSpecialItemPointer(p_type_edge)->reciprocalSpecialId();
        M1Store::Item_lv2* l_new_edge_reciprocal =
            getNew(FULL_EDGE, M1Store::ItemType(l_reciprocal_type_si_id));
        l_new_edge_reciprocal->setOrigin_lv1(p_target->item_id());
        l_new_edge_reciprocal->setTarget_lv1(this->item_id());

        // mutual reciprocal hook-up of the 2 edges
        l_new_edge->setReciprocal_lv1(l_new_edge_reciprocal->item_id());
        l_new_edge_reciprocal->setReciprocal_lv1(l_new_edge->item_id());

        qCDebug(g_cat_lv2_members) << QString("Reciprocal edge created: %1 --> %2")
                                          .arg(l_new_edge->dbgTypeShort())
                                          .arg(l_new_edge_reciprocal->dbgTypeShort());

        // it is IMPOSSIBLE to determine a "reciprocal edge above" from p_edge_above
        // only edge positioning available is from the special item flag SI_INSERT_AT_TOP of the reciprocal type
        // if it is not set. the insertion is below the autp edge by default
        p_target->installFullEdge(l_new_edge_reciprocal,
                                  l_reciprocal_type_si_id,
                                  nullptr, // no edge above
                                  M1Store::StorageStatic::getSpecialItemPointer(l_reciprocal_type_si_id)->flags() & M1Env::SI_INSERT_AT_TOP);
    }
    // insert the direct edge into one of the edge rings (special or ordinary) of this item
    this->installFullEdge(l_new_edge, p_type_edge, p_edge_above, p_at_top);

    qCDebug(g_cat_lv2_members) << QString("Returning new edge: %1").arg(l_new_edge->dbgShort());
    M1_FUNC_EXIT
    return l_new_edge;
}

/**
 * @brief insert a newly created edge into one of the 2 edge rings (special or ordinary) of this item
 *
 * If p_edge_above = nullptr, the edge is positioned below the auto edge (if there is one)
 * unless p_at_top is set or if there is no auto edge (like in the special edge ring)
 *
 * \todo implement visible ISA edges
 *
 * @param p_new_edge the newly created edge (as an Item_lv2*)
 * @param p_edge_type the edge type, as SpecialItemID
 * @param p_edge_above the existing edge below which the new one is to be inserted (or nullptr)
 * @param p_at_top if true, insert new edge at top of relevant ring, regardless of the presence of an auto edge
 */
//
void M1Store::Item_lv2::installFullEdge(Item_lv2* p_new_edge, const SpecialItemID p_edge_type, Item_lv2* p_edge_above, bool p_at_top){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("{%3} adding full edge [%1] at top? %2")
                      .arg(p_new_edge->dbgShort())
                      .arg(p_at_top)
                      .arg(this->dbgShort()))

    // cannot link simple items to anything
    Q_ASSERT_X(this->isFullVertex() || this->isFullEdge(),
               "Item_lv2::installFullEdge()", "Cannot add an edge to a simple edge or vertex");

    // determine in which ring the edge is to be inserted
    bool l_edge_is_special =
        p_edge_type == G_VOID_SI_ID ? false : M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->flags() & SI_IS_SPECIAL_EDGE;

    ItemID l_first_edge_id = l_edge_is_special ? this->firstEdgeSpecial_item_id() : this->firstEdge_item_id();

    // indicates whether the new edge is inserted at the top of the ring,
    // and must therefore take the place of the first edge (of the relevant ring)
    bool l_at_top = false;

    // id of the new edge
    ItemID l_new_edge_id = p_new_edge->item_id();
    if(p_edge_above == nullptr){
        qCDebug(g_cat_lv2_members) << QString("No edge above provided");
        // no edge above provided
        if(l_first_edge_id == G_VOID_ITEM_ID){ // case in which this item does not have any edge yet (in the relevant ring)
            qCDebug(g_cat_lv2_members) << QString("inserting in empty edge ring");
            l_at_top = true;

            // link the new edge to itself
            // no longer necessary bc done by default in createNew()
            // p_new_edge->setPrevious(l_new_edge_id);
            // p_new_edge->setNext(l_new_edge_id);
        }
        else{
            // determine DEFAULT edge above (needed bc p_edge_above is null here) based on the following situations ..
            M1Store::Item_lv2* l_edge_above;
            if(p_new_edge->getOrigin_lv2()->isFullVertex() && !l_edge_is_special  && !p_at_top){
                // .. BELOW the AUTO edge if the origin is a full vertex (and the edge type does not require a special edge)
                l_edge_above = p_new_edge->getOrigin_lv2()->getAutoEdge_lv2();
                l_at_top = false; // just to be sure
            } else {
                // .. ABOVE the current first edge (of the appropriate ring) otherwise (including p_at_top set)
                l_edge_above = this->getExisting(l_first_edge_id)->get_previous_lv2();
                // this would in fact insert the new edge at the BOTTOM because "above the first edge" is also the last (bc it is a ring)
                // however, the flag below will make sure that the new edge becomes the first edge and so it will indeed be at top
                l_at_top = true;
            }

            qCDebug(g_cat_lv2_members) << QString("l_at_top before insetion: %1").arg(l_at_top);
            insertEdgeBelow(p_new_edge, l_edge_above);
        }
    } else { // p_edge_above is not null (and p_at_top is therefore irrelevant)
        qCDebug(g_cat_lv2_members) << QString("[%1] Edge above was provided").arg(this->dbgShort());
        Q_ASSERT_X(l_first_edge_id != G_VOID_ITEM_ID,
                   "Item_lv2::installFullEdge()", "Cannot install an edge into an empty ring if edge above provided");
        Q_ASSERT_X(M1Env::SKIP_HEAVY_CHECKING || this->edgeBelongs(p_edge_above, l_edge_is_special),
                   "Item_lv2::installFullEdge()",
                   "the given edge above does not belong to this ring");

        l_at_top = false; // just to be sure
        // WRONG!! will be inserted at the top of the ring only if consistent with the edge above given
        // l_at_top = p_at_top && (p_edge_above->next_item_id() == l_first_edge_id);
        insertEdgeBelow(p_new_edge, p_edge_above);
    }

    if(l_at_top){
        qCDebug(g_cat_lv2_members) << QString("Set the new edge as first edge");
        // the edge becomes the new first edge of the appropriate ring
        if(l_edge_is_special)
            // add to the special edge ring
            this->setFirstEdgeSpecial_lv1(l_new_edge_id);
        else
            // add to the ordinary edge ring
            this->setFirstEdge_lv1(l_new_edge_id);
    }

    qCDebug(g_cat_lv2_constructors) << QString("%1 Installed").arg(p_new_edge->dbgShort());
    M1_FUNC_EXIT
}

/**
 * @brief [Static] Does the actual insertion work
 * @param p_new_edge
 * @param p_edge_above
 */
void M1Store::Item_lv2::insertEdgeBelow(Item_lv2* p_new_edge, Item_lv2* p_edge_above){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("inserting in (non empty) edge ring"))
    Q_ASSERT_X(p_edge_above != nullptr, "Item_lv2::insertEdgeBelow()", "p_edge_above is nullptr");
    M1Store::Item_lv2* l_next_edge = p_edge_above->get_next_lv2();

    // appropriate next/previous hookups
    p_new_edge->setPrevious_lv1(p_edge_above->item_id());
    p_new_edge->setNext_lv1(l_next_edge->item_id());

    p_edge_above->setNext_lv1(p_new_edge->item_id());
    l_next_edge->setPrevious_lv1(p_new_edge->item_id());

    M1_FUNC_EXIT
}

/**
 * @brief link an item to another
 * @param p_target the target (as an Item_lv2+)
 * @param p_mnemonic_edge the edge type (as a mnemonic)
 * @param p_edge_above the existing edge below which the new one is to be inserted (or nullptr)
 * @param p_at_top if true, inser tnew edge  at top of relevant ring
 * @return the new edge (Item_lv2*)
 */
M1Store::Item_lv2* M1Store::Item_lv2::linkTo(Item_lv2* p_target, const char* p_mnemonic_edge, Item_lv2* p_edge_above, bool p_at_top){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("link to: %1 [%2]")
                      .arg(p_target->dbgShort())
                      .arg(p_mnemonic_edge))

    M1Store::Item_lv2* l_ret = linkTo(p_target, StorageStatic::getSpecialItemPointer(p_mnemonic_edge)->specialId(), p_edge_above, p_at_top);

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief link an item to another
 * @param p_target_id the target (as an ItemID)
 * @param p_type the edge type (as a SpecialItemID)
 * @param p_edge_above the existing edge below which the new one is to be inserted (or nullptr)
 * @param p_at_top if true, inser tnew edge  at top of relevant ring
 * @return the new edge (Item_lv2*)
 */
M1Store::Item_lv2* M1Store::Item_lv2::linkTo(ItemID p_target_id, const SpecialItemID p_type, Item_lv2* p_edge_above, bool p_at_top){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("link to: %1 [%2]").arg(p_target_id).arg(p_type))
    Q_ASSERT_X(p_target_id != G_VOID_ITEM_ID,
               "Item_lv2::linkTo())", "p_target_id = G_VOID_ITEM_ID");

    M1Store::Item_lv2* l_target = getExisting(p_target_id);
    qCDebug(g_cat_lv2_members) << QString("link to: %1 [%2]")
                                      .arg(l_target->dbgShort())
                                      .arg(StorageStatic::getSpecialItemPointer(p_type)->mnemonic());
    M1Store::Item_lv2* l_ret = linkTo(l_target, p_type, p_edge_above, p_at_top);

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief link an item to another
 * @param p_target_id the target (as an ItemID)
 * @param p_mnemonic_edge the edge type (as a mnemonic)
 * @param p_edge_above the existing edge below which the new one is to be inserted (or nullptr)
 * @param p_at_top if true, inser tnew edge  at top of relevant ring
 * @return the new edge (Item_lv2*)
 */
M1Store::Item_lv2*  M1Store::Item_lv2::linkTo(ItemID p_target_id, const char* p_mnemonic_edge, Item_lv2* p_edge_above, bool p_at_top){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("link to: %1 [%2]").arg(p_target_id).arg(p_mnemonic_edge))
    Q_ASSERT_X(p_target_id != G_VOID_ITEM_ID,
               "Item_lv2::linkTo())", "p_target_id = G_VOID_ITEM_ID");

    M1Store::Item_lv2* l_target = getExisting(p_target_id);
    M1Store::Item_lv2* l_ret = linkTo(l_target, p_mnemonic_edge, p_edge_above, p_at_top);

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief Checking whether an edge belongs to one of the rings of this item
 * @param p_edge edge to test
 * @param p_edge_is_special true --> edge is to be inserted in the special edges ring
 * @return true --> it does
 */
bool M1Store::Item_lv2::edgeBelongs(Item_lv2* p_edge, bool p_edge_is_special){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("Checking whether this edge [%1] belongs to one of the rings of this item [%2]")
                      .arg(p_edge->dbgShort()).arg(this->dbgShort()))
    bool l_ret = false;

    bool l_has_appropriate_ring = p_edge_is_special ?
                                      (this->firstEdgeSpecial_item_id() != G_VOID_ITEM_ID) :
                                      (this->firstEdge_item_id() != G_VOID_ITEM_ID);
    if( l_has_appropriate_ring ){
        // raw ring walk, not an iterator: iterators skip dead edges, but a dead edge still belongs to the ring
        // (and may legitimately be used as an insertion point)
        Item_lv2* l_first = p_edge_is_special ? this->getFirstEdgeSpecial_lv2() : this->getFirstEdge_lv2();
        Item_lv2* l_current = l_first;
        do {
            qCDebug(g_cat_lv2_members) << QString("Current Edge: %1").arg(l_current->dbgHalfRight());
            if(l_current->item_id() == p_edge->item_id()){
                l_ret = true;
                break;
            }
            l_current = l_current->get_next_lv2();
        } while(l_current->item_id() != l_first->item_id());
    }

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief M1Store::Item_lv2::create_descendant
 * @param p_edge_type
 * @param p_label
 * @param p_vertex_type
 * @param p_where
 * @return
 */
M1Store::Item_lv2* M1Store::Item_lv2::create_descendant(
    const SpecialItemID p_edge_type,
    const QString& p_label,
    const SpecialItemID p_vertex_type,
    const M1Store::InsertionPoint p_where){

    M1_FUNC_ENTRY(g_cat_lv2_members,
                  QString("new descendant: %1 --{%2}--> [%3] %4")
                      .arg(this->dbgShort())
                      .arg(M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->mnemonic())
                      .arg(M1Store::StorageStatic::getSpecialItemPointer(p_vertex_type)->mnemonic())
                      .arg(p_label)
                  )
    // cannot give descendants to anything but full vertices or edge
    Q_ASSERT_X(isFullVertex() || isFullEdge(), "Item_lv2::create_descendant()", "cannot give descendants to simple vertices or edges");

    // the new vertex
    M1Store::Item_lv2* l_new_vertex = getNew(M1Store::FULL_VERTEX, M1Store::ItemType(p_vertex_type));
    l_new_vertex->setText_lv1(p_label);

    // link this to it
    // unless it is an ITO from this vertex down to the new one and this is the type vertex corresponding to p_vertex_type
    if( !((p_edge_type == M1Env::ITO_SIID) && (this->specialItemId() == p_vertex_type)) )
        this->linkTo(l_new_vertex, p_edge_type, p_where, M1Store::InsertionPoint::at_top);

    M1_FUNC_EXIT
    return l_new_vertex;
}
/**
 * @brief Create a new vertex linked to this item
 *
 * \todo finish create_descendant() with new parameters for edge insertion point
 *
 * @param p_edge_type type of the edge leading to the new descendant
 * @param p_label label of the new descendant
 * @param p_vertex_type type of the new descendant vertex
 * @param p_edge_above edge below which to install the edge leading to the new descendant
 * @param p_at_top true --> edge leading to the new descendant inserted at top
 * @return the newly created vertex
 */
M1Store::Item_lv2* M1Store::Item_lv2::create_descendant(
    const SpecialItemID p_edge_type,
    const QString& p_label,
    const SpecialItemID p_vertex_type,
    Item_lv2* p_edge_above, const bool p_at_top){

    M1_FUNC_ENTRY(g_cat_lv2_members,
                  QString("new descendant: %1 --{%2}--> [%3] %4")
                      .arg(this->dbgShort())
                      .arg(M1Store::StorageStatic::getSpecialItemPointer(p_edge_type)->mnemonic())
                      .arg(M1Store::StorageStatic::getSpecialItemPointer(p_vertex_type)->mnemonic())
                      .arg(p_label)
                  )
    // cannot give descendants to anything but full vertices or edge
    Q_ASSERT_X(isFullVertex() || isFullEdge(), "Item_lv2::create_descendant()", "cannot give descendants to simple vertices or edges");

    // the new vertex
    M1Store::Item_lv2* l_new_vertex = getNew(M1Store::FULL_VERTEX, M1Store::ItemType(p_vertex_type));
    l_new_vertex->setText_lv1(p_label);

    // link this to it
    // unless it is an ITO from this vertex down to the new one and this is the type vertex corresponding to p_vertex_type
    if( !((p_edge_type == M1Env::ITO_SIID) && (this->specialItemId() == p_vertex_type)) )
        this->linkTo(l_new_vertex, p_edge_type);

    M1_FUNC_EXIT
    return l_new_vertex;
}

/** @}*/
// end of \defgroup LITO

/**
 * @brief [Private] remove this edge (full or simple) from the edge ring of its origin
 *
 * The edge is detached (its next/previous are looped back onto itself) but the item itself is not freed
 */
void M1Store::Item_lv2::removeFromRing(){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("Removing edge from its ring: %1").arg(this->dbgShort()))
    Q_ASSERT_X(this->isFullEdge() || this->isSimpleEdge(), "Item_lv2::removeFromRing()", "not an edge");

    M1Store::Item_lv2* l_origin = this->getOrigin_lv2();
    const ItemID l_id = this->item_id();
    const ItemID l_next_id = this->next_item_id();

    // id of the edge that will replace this one as first edge of the ring, if this one was the first edge
    ItemID l_replacement_id = G_VOID_ITEM_ID;
    if(l_next_id != l_id){
        // ring with at least one other edge --> close the gap
        M1Store::Item_lv2* l_previous = this->get_previous_lv2();
        M1Store::Item_lv2* l_next = this->get_next_lv2();
        l_previous->setNext_lv1(l_next_id);
        l_next->setPrevious_lv1(l_previous->item_id());
        l_replacement_id = l_next_id;
    }
    // otherwise this was the only edge of its ring --> the ring becomes empty (G_VOID_ITEM_ID first edge)

    if(l_origin->firstEdge_item_id() == l_id) l_origin->setFirstEdge_lv1(l_replacement_id);
    if(l_origin->firstEdgeSpecial_item_id() == l_id) l_origin->setFirstEdgeSpecial_lv1(l_replacement_id);

    this->loopNextPrevious();
    M1_FUNC_EXIT
}

/**
 * @brief Remove this edge (and its reciprocal, if any) from the graph
 *
 * The edge items are not freed (no storage recycling yet) but they are no longer reachable from their origins
 * and the incoming edge counters of their targets are decremented accordingly.
 */
void M1Store::Item_lv2::unlinkEdge(){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("Unlinking edge: %1").arg(this->dbgShort()))
    Q_ASSERT_X(this->isFullEdge() || this->isSimpleEdge(), "Item_lv2::unlinkEdge()", "not an edge");

    if(this->isFullEdge()){
        if(this->hasReciprocal()){
            M1Store::Item_lv2* l_reciprocal = this->getReciprocalEdge_lv2();
            l_reciprocal->removeFromRing();
            // the target of the reciprocal is the origin of this edge
            M1Store::Item_lv2* l_rec_target = l_reciprocal->getTarget_lv2();
            if(l_rec_target->isFullVertex() || l_rec_target->isFullEdge()) l_rec_target->addIncomingEdges(-1);
        }
        // incoming edge counters only exist for full items (see Item_lv0::setTarget_lv0())
        M1Store::Item_lv2* l_target = this->getTarget_lv2();
        if(l_target->isFullVertex() || l_target->isFullEdge()) l_target->addIncomingEdges(-1);
    }
    this->removeFromRing();
    M1_FUNC_EXIT
}

/**
 * @brief Mark this edge (and its reciprocal, if any) as deleted by setting the EDGE_DEAD flag
 *
 * The edge stays in its ring (nothing is unhooked, so it can be recovered) but it is ignored by the tree display
 */
void M1Store::Item_lv2::deleteEdge(){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("Deleting (EDGE_DEAD) edge: %1").arg(this->dbgShort()))
    Q_ASSERT_X(this->isFullEdge() || this->isSimpleEdge(), "Item_lv2::deleteEdge()", "not an edge");

    this->setFlag(M1Env::EDGE_DEAD);
    if(this->isFullEdge() && this->hasReciprocal())
        this->getReciprocalEdge_lv2()->setFlag(M1Env::EDGE_DEAD);
    M1_FUNC_EXIT
}

/**
 * @brief Find the item whose edge ring contains this edge, without trusting the origin fields of the edges in the ring
 *
 * The owner is the item (among the origins and targets of the edges of the ring) whose first edge pointer
 * (ordinary or special) points into the ring.
 *
 * @return the ring owner, or nullptr if none could be found (corrupted ring)
 */
M1Store::Item_lv2* M1Store::Item_lv2::getRingOwner_lv2() const{
    Q_ASSERT_X(this->isFullEdge() || this->isSimpleEdge(), "Item_lv2::getRingOwner_lv2()", "not an edge");

    // ids of the edges of the ring (bounded walk, in case the ring is corrupted)
    std::set<ItemID> l_ring;
    QList<ItemID> l_candidates;
    const Item_lv2* l_edge = this;
    for(int l_i = 0; l_i < 1000000 && l_ring.count(l_edge->item_id()) == 0; l_i++){
        l_ring.insert(l_edge->item_id());
        if(l_edge->isFullEdge()){
            l_candidates.append(l_edge->origin_item_id());
            l_candidates.append(l_edge->target_item_id());
        }
        l_edge = l_edge->get_next_lv2();
    }
    // most likely first: the origin field of this edge
    for(ItemID l_id : l_candidates){
        if(l_id == G_VOID_ITEM_ID) continue;
        Item_lv2* l_candidate = getExisting(l_id);
        if(l_candidate == nullptr || !(l_candidate->isFullVertex() || l_candidate->isFullEdge())) continue;
        if(l_ring.count(l_candidate->firstEdge_item_id()) > 0 || l_ring.count(l_candidate->firstEdgeSpecial_item_id()) > 0)
            return l_candidate;
    }
    return nullptr;
}

/**
 * @brief Repair the full edges of the two rings of this item whose origin field is not this item
 *
 * (they were created by the drag & drop bug fixed 2026-11-30: spliced into the ring of the parent but with the row's vertex as origin).
 * For each: origin := this item and, if it has a reciprocal, the target of the reciprocal := this item
 * (the reciprocal is already in the right ring: the one of the target of the repaired edge).
 *
 * Must be called within an M1Store::Transaction
 *
 * @param p_report one line appended per repaired edge
 * @return the number of repaired edges
 */
int M1Store::Item_lv2::repairRingOrigins(QStringList& p_report){
    int l_count = 0;
    for(ItemID l_first_id : {this->firstEdge_item_id(), this->firstEdgeSpecial_item_id()}){
        if(l_first_id == G_VOID_ITEM_ID) continue;
        Item_lv2* l_first = getExisting(l_first_id);
        Item_lv2* l_edge = l_first;
        int l_steps = 0;
        do {
            if(l_edge->isFullEdge() && l_edge->origin_item_id() != this->item_id()){
                QString l_before = l_edge->dbgShort();
                l_edge->setOrigin_lv1(this->item_id());
                if(l_edge->hasReciprocal()){
                    Item_lv2* l_reciprocal = l_edge->getReciprocalEdge_lv2();
                    if(l_reciprocal->target_item_id() != this->item_id()){
                        Item_lv2* l_old_target = l_reciprocal->getTarget_lv2();
                        // setTarget_lv1() increments the incoming edge counter of the new target --> decrement the old one
                        if(l_old_target != nullptr && (l_old_target->isFullVertex() || l_old_target->isFullEdge()))
                            l_old_target->addIncomingEdges(-1);
                        l_reciprocal->setTarget_lv1(this->item_id());
                    }
                }
                p_report.append(QString("[%1] %2  ==>  %3").arg(l_edge->item_id()).arg(l_before).arg(l_edge->dbgShort()));
                l_count++;
            }
            l_edge = l_edge->get_next_lv2();
            l_steps++;
        } while(l_edge->item_id() != l_first_id && l_steps < 1000000);
    }
    return l_count;
}

/**
 * @brief repairRingOrigins() on every full vertex and full edge of the store
 *
 * Must be called within an M1Store::Transaction
 *
 * @param p_report one line appended per repaired edge
 * @return the number of repaired edges
 */
int M1Store::Item_lv2::repairAllRingOrigins(QStringList& p_report){
    int l_count = 0;
    for(ItemID l_id = 0; l_id < M1Store::StorageStatic::nextItemId(); l_id++){
        Item_lv2* l_item = getExisting(l_id);
        if(l_item == nullptr || !(l_item->isFullVertex() || l_item->isFullEdge())) continue;
        l_count += l_item->repairRingOrigins(p_report);
    }
    return l_count;
}

/**
 * @brief [file-local] copy into p_to's free m_type slots the slot types of p_from it does not have yet (no ISA edge creation)
 */
static void copyMissingSlotTypes(const M1Store::Item_lv2* p_from, M1Store::Item_lv2* p_to){
    if((p_from->flags() & M1Env::TYPE_IS_ITEM_ID) || (p_to->flags() & M1Env::TYPE_IS_ITEM_ID)) return;
    for(unsigned int l_i = 0; l_i < 4; l_i++){
        const M1Env::SpecialItemID l_si_id = p_from->getType_si_id(l_i);
        if(l_si_id == M1Env::G_VOID_SI_ID || p_to->isOfType_member(l_si_id)) continue;
        for(unsigned int l_j = 0; l_j < 4; l_j++)
            if(p_to->getType_si_id(l_j) == M1Env::G_VOID_SI_ID){
                p_to->setType_member_si_id(l_j, l_si_id);
                break;
            }
    }
}

/**
 * @brief Merge p_absorbed into this vertex (Drag & Drop "Merge" mode)
 *
 * - label: this label + " " + absorbed label
 * - m_type slot types: union (deduplicated); if more than 4 distinct ones, nothing is done and an error message is returned
 * - edges (both rings, AUTO excepted, dead ones ignored): each live edge of p_absorbed is re-created from this vertex
 *   (same type(s), same open/closed state) and the original is deleted (EDGE_DEAD, or unlinkEdge() for field simple edges)
 *   - an edge whose reciprocal exists is re-created from the far end, below the old reciprocal, so that its position
 *     in the far end's ring (e.g. order of the children of a common parent) is preserved
 *   - on this vertex's side, edges that were above the AUTO edge of p_absorbed go above this one's AUTO edge, the others
 *     at the bottom (same order); special edges at the bottom of the special ring
 *   - edges between the two vertices are deleted; edges duplicating an existing one of this vertex (same type, same target,
 *     or same field type and content) are deleted without being re-created (e.g. ISA to a type both already have)
 *
 * p_absorbed is left with its AUTO edge only (its label and types are not modified). Edges without reciprocal leading
 * to p_absorbed from elsewhere cannot be found and are not redirected.
 *
 * Must be called within an M1Store::Transaction
 *
 * @param p_absorbed the vertex merged into this one
 * @param p_check_only true --> only the checks are performed (no transaction needed)
 * @return empty string on success, error message otherwise (in which case nothing was modified)
 */
QString M1Store::Item_lv2::mergeFrom(Item_lv2* p_absorbed, const bool p_check_only){
    M1_FUNC_ENTRY(g_cat_lv2_members, QString("Merge %1 into %2").arg(p_absorbed->dbgShort()).arg(this->dbgShort()))

    // ------------------------------------------ checks (nothing modified) -------------------------------------------
    auto l_fail = [](const QString& p_msg){ M1_FUNC_EXIT return p_msg; };
    if(p_absorbed == nullptr || p_absorbed == this || p_absorbed->item_id() == this->item_id())
        return l_fail("A vertex cannot be merged with itself.");
    if(!this->isFullVertex() || !p_absorbed->isFullVertex())
        return l_fail("Only full vertices can be merged.");
    if((this->flags() & M1Env::IS_SPECIAL) || (p_absorbed->flags() & M1Env::IS_SPECIAL))
        return l_fail("Special vertices (types, Home, ...) cannot be merged.");
    if((this->flags() & M1Env::TYPE_IS_ITEM_ID) || (p_absorbed->flags() & M1Env::TYPE_IS_ITEM_ID))
        return l_fail("Vertices with an ItemID type cannot be merged.");

    // union of the m_type slot types
    QList<SpecialItemID> l_types;
    for(const Item_lv2* l_v : {static_cast<const Item_lv2*>(this), static_cast<const Item_lv2*>(p_absorbed)})
        for(unsigned int l_i = 0; l_i < 4; l_i++){
            const SpecialItemID l_si_id = l_v->getType_si_id(l_i);
            if(l_si_id != G_VOID_SI_ID && !l_types.contains(l_si_id)) l_types.append(l_si_id);
        }
    if(l_types.size() > 4){
        QStringList l_mnemonics;
        for(SpecialItemID l_si_id : l_types) l_mnemonics.append(StorageStatic::getSpecialItemPointer(l_si_id)->mnemonic());
        return l_fail(QString("Not enough room for the types of the merged vertex: %1 distinct types (%2), 4 at most.")
                          .arg(l_types.size()).arg(l_mnemonics.join(", ")));
    }

    // live edges of p_absorbed: ordinary ring (with their position relative to the AUTO edge), then special ring
    struct EdgeToMove{ Item_lv2* m_edge; bool m_above_auto; bool m_special; };
    QList<EdgeToMove> l_edges;
    {
        bool l_above_auto = true;
        for(const bool l_special : {false, true}){
            const ItemID l_first_id = l_special ? p_absorbed->firstEdgeSpecial_item_id() : p_absorbed->firstEdge_item_id();
            if(l_first_id == G_VOID_ITEM_ID) continue;
            Item_lv2* l_edge = getExisting(l_first_id);
            int l_guard = 0;
            do {
                if(l_edge->isFullEdge() && ((l_edge->flags() & M1Env::IS_AUTO) || l_edge->isOfType_member(M1Env::AUTO_SIID)))
                    l_above_auto = false;
                else if(!l_edge->isDead()){
                    if((l_edge->flags() & M1Env::TYPE_IS_ITEM_ID) || l_edge->getType_si_id(0) == G_VOID_SI_ID)
                        return l_fail(QString("Edge without a special type: %1").arg(l_edge->dbgShort()));
                    l_edges.append({l_edge, !l_special && l_above_auto, l_special});
                }
                l_edge = l_edge->get_next_lv2();
            } while(l_edge->item_id() != l_first_id && ++l_guard < 1000000);
        }
    }

    // existing live edges of this vertex (for deduplication): full --> (type, target), simple --> (type, content)
    QSet<QPair<SpecialItemID, ItemID>> l_existing_full;
    QSet<QPair<SpecialItemID, QString>> l_existing_fields;
    for(ItemID l_first_id : {this->firstEdge_item_id(), this->firstEdgeSpecial_item_id()}){
        if(l_first_id == G_VOID_ITEM_ID) continue;
        Item_lv2* l_edge = getExisting(l_first_id);
        int l_guard = 0;
        do {
            if(!l_edge->isDead()){
                if(l_edge->isFullEdge()) l_existing_full.insert({l_edge->getType_si_id(0), l_edge->target_item_id()});
                else if(l_edge->isSimpleEdge()) l_existing_fields.insert({l_edge->getType_si_id(0), QString(l_edge->text())});
            }
            l_edge = l_edge->get_next_lv2();
        } while(l_edge->item_id() != l_first_id && ++l_guard < 1000000);
    }

    if(p_check_only){
        M1_FUNC_EXIT
        return QString();
    }

    // ------------------------------------------ modifications ------------------------------------------------------
    // label
    const QString l_absorbed_label = QString(p_absorbed->text());
    if(!l_absorbed_label.isEmpty()){
        const QString l_label = QString(this->text());
        this->setText_lv1(l_label.isEmpty() ? l_absorbed_label : l_label + " " + l_absorbed_label);
    }

    // m_type slot types
    copyMissingSlotTypes(p_absorbed, this);

    // edges above AUTO are inserted at the top of this vertex's ring --> processed in reverse to keep their order
    QList<EdgeToMove> l_ordered;
    for(int l_i = l_edges.size() - 1; l_i >= 0; l_i--) if(l_edges[l_i].m_above_auto) l_ordered.append(l_edges[l_i]);
    for(const EdgeToMove& l_e : l_edges) if(!l_e.m_above_auto) l_ordered.append(l_e);

    for(const EdgeToMove& l_e : l_ordered){
        Item_lv2* l_edge = l_e.m_edge;
        const SpecialItemID l_type = l_edge->getType_si_id(0);

        // field (simple edge)
        if(l_edge->isSimpleEdge()){
            const QString l_content = QString(l_edge->text());
            if(!l_existing_fields.contains({l_type, l_content})){
                Item_lv2* l_new = this->setFieldEdgeForceNew(l_content, l_type);
                copyMissingSlotTypes(l_edge, l_new);
                l_existing_fields.insert({l_type, l_content});
            }
            l_edge->unlinkEdge();
            continue;
        }

        // full edge
        const ItemID l_target_id = l_edge->target_item_id();
        if(l_target_id == this->item_id() || l_target_id == p_absorbed->item_id() || l_existing_full.contains({l_type, l_target_id})){
            l_edge->deleteEdge();
            continue;
        }
        Item_lv2* l_target = l_edge->getTarget_lv2();
        const InsertionPoint l_where = l_e.m_special ? InsertionPoint::at_bottom_force_special :
                                           (l_e.m_above_auto ? InsertionPoint::at_top : InsertionPoint::at_bottom);
        Item_lv2* l_new_edge;
        if(l_edge->hasReciprocal() && (l_target->isFullVertex() || l_target->isFullEdge()) &&
           (StorageStatic::getSpecialItemPointer(l_edge->getReciprocalEdge_lv2()->getType_si_id(0))->flags() & SI_HAS_RECIPROCAL)){
            // created from the far end, below the old reciprocal
            Item_lv2* l_old_reciprocal = l_edge->getReciprocalEdge_lv2();
            Item_lv2* l_new_reciprocal = l_target->linkTo(this, l_old_reciprocal->getType_si_id(0),
                                                          InsertionPoint::below_specified, l_where, l_old_reciprocal);
            copyMissingSlotTypes(l_old_reciprocal, l_new_reciprocal);
            if(l_old_reciprocal->flags() & M1Env::EDGE_IS_OPEN) l_new_reciprocal->setFlag(M1Env::EDGE_IS_OPEN);
            l_new_edge = l_new_reciprocal->getReciprocalEdge_lv2();
        }
        else
            l_new_edge = this->linkTo(l_target, l_type, l_where, InsertionPoint::at_bottom);
        copyMissingSlotTypes(l_edge, l_new_edge);
        if(l_edge->flags() & M1Env::EDGE_IS_OPEN) l_new_edge->setFlag(M1Env::EDGE_IS_OPEN);
        l_existing_full.insert({l_type, l_target_id});
        l_edge->deleteEdge();
    }

    M1_FUNC_EXIT
    return QString();
}
