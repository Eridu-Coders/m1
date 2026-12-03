#ifndef M1_LV0_ITEM_H
#define M1_LV0_ITEM_H

#include <QDateTime>
#include <QLoggingCategory>

#include "m1A_constants.h"

/** \defgroup LV0 Level 0 Item - Class M1Store::Item_lv0 and others
 *
 *  Base item instance level. Data as stored in the mmap() areas.
 */

namespace M1Store{

using namespace M1Env;
    // ----------------------------------------- ItemType ----------------------------------------------------
    /**
     * @brief Type slot of an Item: either one full ItemID or four SpecialItemIDs (8 bytes in all).
     *
     * The same 8 bytes are read in one of two ways, selected by the TYPE_IS_ITEM_ID flag of the owning Item_lv0:
     * - **ItemID mode**: the type is one arbitrary vertex of the graph (m_type_item).
     * - **Special mode**: up to 4 special item types (m_type_short[0..3]), unused slots set to G_VOID_SI_ID.
     *   This is the normal case: most vertices carry 1 to 4 special types (e.g. TEXT_CHUNK + TEI_HI).
     *
     * ItemType does not know which mode it is in. The owning Item_lv0 decides through its flags.
     * Copy and assignment copy the whole 8 bytes, whatever the mode.
     *
     * \ingroup LV0
     */
    class ItemType{
        friend class Item_lv0;
    private:
        /**
         * @brief The 8-byte type storage, read according to the owning item's TYPE_IS_ITEM_ID flag.
         */
        union {
            ItemID m_type_item;             ///< ItemID mode: ID of the vertex that is this item's type
            SpecialItemID m_type_short[4];  ///< Special mode: up to 4 special type IDs, unused slots = G_VOID_SI_ID
        } t;

        /**
         * @brief Puts the type in Special mode with all 4 slots empty (G_VOID_SI_ID).
         *
         * The owning Item_lv0 is responsible for clearing its TYPE_IS_ITEM_ID flag to match.
         */
        void initSpecials(){
            t.m_type_short[0] = G_VOID_SI_ID;
            t.m_type_short[1] = G_VOID_SI_ID;
            t.m_type_short[2] = G_VOID_SI_ID;
            t.m_type_short[3] = G_VOID_SI_ID;
        }
        /**
         * @brief Puts the type in ItemID mode, with no type vertex yet (G_VOID_ITEM_ID).
         *
         * The owning Item_lv0 is responsible for setting its TYPE_IS_ITEM_ID flag to match.
         */
        void initItem(){t.m_type_item = G_VOID_ITEM_ID;}
    public:
        /**
         * @brief Default constructor: Special mode, all 4 slots empty (G_VOID_SI_ID).
         */
        ItemType(){initSpecials();}

        /**
         * @brief Copy constructor: copies all 8 bytes, whatever the mode.
         * @param p_type_item_id the ItemType to copy
         */
        ItemType(const ItemType& p_type_item_id){ t.m_type_item = p_type_item_id.t.m_type_item;}

        /**
         * @brief Constructs an ItemID-mode type.
         *
         * The owning Item_lv0 must have its TYPE_IS_ITEM_ID flag set.
         * @param p_item_id ID of the vertex that will be the type
         */
        ItemType(const ItemID p_item_id) { t.m_type_item = p_item_id; }

        ItemType(const SpecialItemID p_0, const SpecialItemID p_1, const SpecialItemID p_2, const SpecialItemID p_3);

        /**
         * @brief Constructs a Special-mode type with a single special type in slot 0, the other 3 slots empty.
         * @param p_0 special type for slot 0
         */
        ItemType(const SpecialItemID p_0) : ItemType(p_0, G_VOID_SI_ID, G_VOID_SI_ID, G_VOID_SI_ID){}

        /**
         * @brief Assignment: copies all 8 bytes, whatever the mode.
         * @param p_type_class the ItemType to copy
         */
        void operator=(const ItemType& p_type_class){ t.m_type_item = p_type_class.t.m_type_item;}

        /**
         * @brief Stores an ItemID type, overwriting all 4 special slots.
         *
         * The owning Item_lv0 must have its TYPE_IS_ITEM_ID flag set.
         * @param p_item_id ID of the vertex that will be the type
         */
        void setItemIDType(const ItemID p_item_id) { t.m_type_item = p_item_id;}

        /**
         * @brief Reads the type as an ItemID.
         *
         * Only meaningful in ItemID mode. In Special mode it returns the 4 slots packed into 64 bits.
         * @return ID of the type vertex
         */
        ItemID getItemIDType() const {return t.m_type_item; }

        void setSpecialType(const unsigned int p_index, const SpecialItemID p_si_id);
        SpecialItemID getSpecialType(const unsigned int p_index) const;

        QString dbgString() const;
        QString dbgStringHr(const bool p_is_item_id = false) const;
    };

    // ----------------------------------------- Item ----------------------------------------------------
    /**
     * @brief Raw storage record of a graph item (vertex or edge): exactly 128 bytes, living in the items mmap() area.
     *
     * Instances are never constructed normally. A pointer into the mmap() area is cast to Item_lv0*,
     * and Item_lv1/Item_lv2 add behaviour on top without adding any data.
     *
     * Every item starts with 3 shared members (ID, flags, type). The rest is a 4-way union. The branch is selected by
     * `m_flags & ITEM_NATURE_MASK`:
     * | Nature        | Flags | Union branch | Main contents                                                                                              |
     * |---------------|-------|--------------|------------------------------------------------------------------------------------------------------------|
     * | FULL_VERTEX   | 0x1   | p.v.f        | extra flags, incoming edge count, dates, edge ring heads (ordinary + special), AUTO edge, text / string ID |
     * | SIMPLE_VERTEX | 0x3   | p.v.s        | local text only (reserved for future developments, not created at present)                                 |
     * | FULL_EDGE     | 0x0   | p.e.f        | same header as a full vertex + origin, target, previous/next in ring, reciprocal                           |
     * | SIMPLE_EDGE   | 0x2   | p.e.s        | origin, previous/next in ring, text or string ID (used for fields)                                         |
     *
     * Text that fits goes into the branch's local `m_text`. Longer text goes into the string store (m_string_id).
     *
     * The lv0 setters and getters do no checking of their own. Their only check on the item's nature is a Q_ASSERT,
     * which is compiled out of release builds. Callers must use the member that matches the item's nature.
     *
     * \ingroup LV0
     */
    class Item_lv0{
        friend class StorageStatic;
        friend class Item_lv2;
        friend class Archive;       // reads logged item images (transaction descriptions)
    private:
        /** \defgroup ShareMb Shared Members - present in all 4 kinds of Items
         * \ingroup LV0
         *
         * These sit at the same offsets in every item, whatever its nature, so they can be read before the nature is known.
         * @{
         */
        ItemID m_item_id;   ///< (0) Item ID = slot index in the items mmap() area (byte offset = m_item_id * 128)
        FlagField m_flags;  ///< (1) Primary flags: nature (ITEM_NATURE_MASK), TYPE_IS_ITEM_ID, IS_SPECIAL, EDGE_DEAD, ...
        ItemType m_type;    ///< (2) Item type, either one ItemID or 4 SpecialItemIDs, depending on TYPE_IS_ITEM_ID in m_flags
        /**@}*/ //end of ShareMb

        /** \defgroup SpecMb Branch-specific Members - present in only one kind of Item (= branch of the 4-way union)
         * \ingroup LV0
         *
         * The branch is selected by `m_flags & ITEM_NATURE_MASK` (see the Item_lv0 class description). Numbers in
         * parentheses are member positions within the record, counting the 3 shared members (0) to (2).
         * Local text buffers are \0 terminated when shorter than their capacity. Longer text goes to the string store.
         * Edge rings are circular: a lone edge has previous = next = itself.
         * @{
         */
        union{
            union{
                struct{
                    StringID m_search_string_id;                ///< (3) ID of the search string in the string store, if any (G_VOID_ITEM_ID otherwise)
                    char m_text[SIMPLE_VERTEX_TEXT_LEN];        ///< (4) Local text (96 bytes)
                }s; ///< Simple Vertex branch (reserved for future developments)
                struct{
                    FlagField m_flags_extra;                    ///< (3) Extra flag field
                    ItemCounter m_incoming_edges;               ///< (4) Number of incoming edges (edges whose target is this item)
                    Date m_creation_date;                       ///< (5) Creation date
                    Date m_lastmod_date;                        ///< (6) Last modification date
                    ItemID m_first_edge;                        ///< (7) Head of the ordinary edge ring, if any (G_VOID_ITEM_ID otherwise)
                    ItemID m_first_edge_special;                ///< (8) Head of the special edge ring, if any (G_VOID_ITEM_ID otherwise)
                    char m_text[FULL_VERTEX_TEXT_LEN];          ///< (9) Local text (32 bytes), used when the label fits

                    ItemID m_auto_edge;                         ///< (10) ID of the AUTO edge, if any (G_VOID_ITEM_ID otherwise)
                    StringID m_string_id;                       ///< (11) ID of the label in the string store, if too long for m_text (G_VOID_ITEM_ID otherwise)
                    StringID m_search_string_id;                ///< (12) ID of the search string in the string store, if any (G_VOID_ITEM_ID otherwise)
                }f; ///< Full Vertex branch
            }v; ///< Vertex branches (simple / full)
            union{
                struct{
                    StringID m_search_string_id;                ///< (3) ID of the search string in the string store, if any (G_VOID_ITEM_ID otherwise)
                    ItemID m_v_origin;                          ///< (4) Origin item (simple edges have no target)
                    ItemID m_e_previous;                        ///< (5) Previous edge in the origin's circular ring
                    ItemID m_e_next;                            ///< (6) Next edge in the origin's circular ring
                    StringID m_string_id;                       ///< (7) ID of the value in the string store, if too long for m_text (G_VOID_ITEM_ID otherwise)
                    char m_text[SIMPLE_EDGE_TEXT_LEN];          ///< (8) Local text (64 bytes): the field value
                }s; ///< Simple Edge branch (fields)
                struct{
                    FlagField m_flags_extra;                    ///< (3) Extra flag field
                    ItemCounter m_incoming_edges;               ///< (4) Number of incoming edges (edges whose target is this edge)
                    Date m_creation_date;                       ///< (5) Creation date
                    Date m_lastmod_date;                        ///< (6) Last modification date
                    ItemID m_first_edge;                        ///< (7) Head of this edge's own ordinary edge ring, if any (G_VOID_ITEM_ID otherwise)
                    ItemID m_first_edge_special;                ///< (8) Head of this edge's own special edge ring, if any (G_VOID_ITEM_ID otherwise)
                    char m_text[FULL_EDGE_TEXT_LEN];            ///< (9) Local text (16 bytes, no string store fallback)

                    ItemID m_v_origin;                          ///< (10) Origin item
                    ItemID m_v_target;                          ///< (11) Target item
                    ItemID m_e_previous;                        ///< (12) Previous edge in the origin's circular ring
                    ItemID m_e_next;                            ///< (13) Next edge in the origin's circular ring
                    ItemID m_e_reciprocal;                      ///< (14) Reciprocal edge (target → origin), if any (G_VOID_ITEM_ID otherwise)
                }f; ///< Full Edge branch
            }e; ///< Edge branches (simple / full)
        }p; ///< Branch-specific part of the record (selected by the item's nature)
        /**@}*/ //end of SpecMb
    public:
        // number of bits == 1 in a flag field (for set/unset flags)
        static unsigned short count_1_bits(const FlagField p_flag);

        /**
         * @brief Default constructor: does nothing and leaves every member uninitialized. Used only in tests.
         *
         * Real items are never constructed. A pointer into the items mmap() area is cast to Item_lv0* and then
         * set up with initializeMembers_lv0().
         */
        Item_lv0(){}
        Item_lv0(const ItemID p_item_id,
                 const FlagField p_flags,
                 const ItemType& p_type);

        // ------------------------ Setters ---------------------------------------------------------
        // to be used in real situations when instantiating from an mmap() area pointer
        void initializeMembers_lv0(const ItemID p_item_id,
                               const FlagField p_flags,
                               const ItemType& p_type);
        void initializeMembers_lv0();

        void setType_member_lv0(const ItemType& p_type);
        void setFlags_lv0(const FlagField p_flags, const bool p_force_init = false);
        void setFlagsExtra_lv0(const FlagField p_flags);
        void setOrigin_lv0(const ItemID p_origin);
        void setTarget_lv0(const ItemID p_target);
        void setPrevious_lv0(const ItemID p_previous);
        void setNext_lv0(const ItemID p_next);
        void setReciprocal_lv0(const ItemID p_reciprocal);
        void setFirstEdge_lv0(const ItemID p_first_edge);
        void setAutoEdge_lv0(const ItemID p_auto_edge);
        void setFirstEdgeSpecial_lv0(const ItemID p_first_edge_special);
        void setCreationDate_lv0(const QDateTime& p_date);
        void setCD2Now_lv0();
        void setLastmodDate_lv0(const QDateTime& p_date);
        void setLMD2Now_lv0();
        void setIncomingEdges_lv0(const ItemCounter p_incoming_edges);
        void setText_lv0(const QString& p_text);
        void setSearchString_lv0(const QString& p_search_string);

        // void setType_member_si_id(const unsigned int p_index, const SpecialItemID p_type);
        // void setType_member_item_id(const ItemID p_type_item_id);
        // void setFlag(const FlagField p_flag, const bool p_force_init = false);
        // void unSetFlag(const FlagField p_flag, const bool p_force_init = false);
        // void setFlagExtra(const FlagField p_flag);
        // void unSetFlagExtra(const FlagField p_flag);
        // void storeSpecialItemID(const SpecialItemID p_si_id);
        // void addIncomingEdges(const ItemCounter p_add); // can be negative

        // ------------------------ Getters ---------------------------------------------------------
        ItemType& getType();
        SpecialItemID specialItemId();
        ItemID item_id() const;
        FlagField flags() const;
        SpecialItemID getType_si_id(const unsigned int p_index) const;
        ItemID getType_item_id() const;
        FlagField flagsExtra() const;
        ItemID origin_item_id() const;
        ItemID target_item_id() const;
        ItemID previous_item_id() const;
        ItemID next_item_id() const;
        ItemID reciprocal_item_id() const;
        ItemID firstEdge_item_id() const;
        ItemID autoEdge_item_id() const;
        ItemID firstEdgeSpecial_item_id() const;
        QDateTime creationDate() const;
        QDateTime lastmodDate() const;
        StringID string_id() const;
        StringID searchString_id() const;
        QString searchString() const;
        ItemCounter incomingEdges() const;
        char* text() const;

        bool isOfType_member(const ItemID p_type) const;
        bool isOfType_member(const SpecialItemID p_type) const;
        bool isOfType_member(const char* p_type) const;

        QString dbgString() const;
        QString dbgTypeShort() const;
        QString dbgShort() const;
        QString getTypeDbg_string(){return m_type.dbgString();}
    };

    // ----------------------------------------- SpecialItem ----------------------------------------------------
    /**
     * @brief The Special Item class - Quick access for types, anchor nodes, etc - 64 bytes long.
     *
     * Instances of this class live in the special items mmap() area
     * \ingroup LV0
     *
     * @todo Remove m_si_id from SpecialItem and m_item_id from Item_lv0
     * @todo bring m_mnemonic to 6 chars, to add \0 at the end
     */

    class SpecialItem{
    private:
        FlagField m_flags;                  ///< [8] flags
        ItemID m_item_id;                   ///< [8] ItemID of corresponding item (= G_VOID_ID if none)
        SpecialItemID m_si_id;              ///< [2] 16 bit special item id
        SpecialItemID m_si_id_reciprocal;   ///< [2] 16 bit special item id of the reciprocal type (for edge types only, SI_HAS_RECIPROCAL must be set)
        // StringID_16 m_icon_path;            ///< [2] path to icon (stored in the general string table)
        // StringID m_icon_path;               ///< [4] path to icon (stored in the general string table)
        char m_mnemonic[5];                 ///< [5] menmonic
        char m_label[SPECIAL_ITEM_LABEL_LEN];   ///< [39] label (UTF-8, \0 terminated, len = 39 to make total 64)
    public:
        static SpecialItem* cm_dummy;
        /**
         * @brief SpecialItem default constructor.
         * Never called normally bc class resides in mmap() area
         */
        SpecialItem(){}
        /**
         * @brief SpecialItem default destructor.
         * Never called normally bc class resides in mmap() area
         */
        ~SpecialItem(){}
        SpecialItem(const char* p_mnemo);

        void setAttr(const ItemID p_item_id, const SpecialItemID p_si_id,
                     const FlagField p_flags, const char* p_mnemonic, const char* p_label = nullptr);

        /// reciprocal ID setter
        void setReciprocal(const SpecialItemID p_si_id){m_si_id_reciprocal = p_si_id;}

        SpecialItemID specialId() const {return m_si_id;}               ///< special ID getter
        SpecialItemID reciprocalSpecialId() const {return m_si_id_reciprocal;}
                                                                        ///< reciprocal SI ID getter
        ItemID itemId() const {return m_item_id;}                       ///< ItemID getter
        FlagField flags() const {return m_flags;}                       ///< flags getter
        const char* mnemonic_raw() const {return m_mnemonic;}           ///< raw mnemonic pointer getter (!! NOT a \0 terminated string)

        QString mnemonic() const;
        QString label() const {return QString::fromUtf8(m_label);}     ///< label getter
        /// "<mnemonic> — <label>" (mnemonic alone if no label) - used for type selection combos
        QString mnemonicAndLabel() const {
            const QString l_label = label();
            return l_label.isEmpty() ? mnemonic() : QString("%1 \u2014 %2").arg(mnemonic(), l_label);
        }
        QString dbgString() const;
    };

} // end namespace M1Store

/**
 * \defgroup OperatorOverload_lv0 << Operator overloading for debug purposes (Item_lv0)
 * @ingroup DebugLog
 * @{
 */
    QDebug operator<<(QDebug d, M1Store::ItemType p);
    QDebug operator<<(QDebug d, M1Store::ItemType* p);

    QDebug operator<<(QDebug d, M1Store::Item_lv0 p);
    QDebug operator<<(QDebug d, M1Store::Item_lv0* p);

    QDebug operator<<(QDebug d, M1Store::SpecialItem p);
    QDebug operator<<(QDebug d, M1Store::SpecialItem* p);
/**@}*/ //end of OperatorOverload_lv0
#endif // M1_LV0_ITEM_H
