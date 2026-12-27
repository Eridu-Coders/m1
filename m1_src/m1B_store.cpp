#include <QtGlobal>
#include <QDebug>
#include <QIcon>

#include <sys/mman.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <cmath>

#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_store.h"
#include "m1B_archive.h"
#include "m1B_lv2_iterators.h"

// LMDB helper macros taken from the examples in the distrib. (require declaration "int l_rc;" wherever used)
// cannot be factored back into m1B_store.h for some reason
#define E(expr) CHECK((l_rc = (expr)) == MDB_SUCCESS, #expr)
#define CHECK(test, msg) if( !(test) ) \
{qCCritical(g_cat_store) << QString("[LMDB errno/msg: %1/%2] - %3").arg(l_rc).arg(mdb_strerror(l_rc), msg); qFatal("Aborting/LMDB");}

Q_LOGGING_CATEGORY(g_cat_store, "store.storage")
Q_LOGGING_CATEGORY(g_cat_silence, "dump")

fs::path M1Store::StorageStatic::cm_lmdb_dir;                // path to storage directory
fs::path M1Store::StorageStatic::cm_mmap_filepath_specials;  // path to specials mmap() file
// fs::path M1Store::Storage::cm_mmap_filepath_items;     // path to items mmap() file

// class members holding the LMDB session data
MDB_env* M1Store::StorageStatic::cm_lmdb_env = NULL;  // LMDB environment
MDB_dbi M1Store::StorageStatic::cm_dbi_util;          // Utilities table handle
MDB_dbi M1Store::StorageStatic::cm_dbi_string;        // string table handle

/// Icon paths
QVector<QString> M1Store::StorageStatic::cm_icon_path;
/// loaded Icons
QVector<QIcon*> M1Store::StorageStatic::cm_type_icon;

// class members holding counters for next IDs for items and string table (current value saved in utilities table between sessions)
M1Store::ItemID M1Store::StorageStatic::cm_next_item{0};
M1Store::ItemID M1Store::StorageStatic::cm_next_string{0};
M1Store::SpecialItemID M1Store::StorageStatic::cm_next_special{0};
// current version of graph structure
unsigned int M1Store::StorageStatic::cm_current_version{1};
unsigned int M1Store::StorageStatic::cm_upgraded_from{1};
std::map<unsigned int, std::function<void()>> M1Store::StorageStatic::cm_registered_migrations;
unsigned int M1Store::StorageStatic::cm_tei_editor_font_size{0};

// Mnemonic --> SpecialItem* associative array
std::map<QString, M1Store::SpecialItem*> M1Store::StorageStatic::cm_mnemonic_to_special;
std::map<M1Env::ItemID, M1Store::SpecialItem*> M1Store::StorageStatic::cm_item_id_to_special;

/**
 * \defgroup StoreOpenClose Sets-up and closes the storage environment
 * @ingroup STORE
 */
/**@{*/

/**
 * @brief initialize LMDB environment (util + string) and mmap() areas for items and specials.
 *
 * Also does version updates and sets constants values depending on up to date version
 *
 * \todo make things safer on account of env being initially opened with MDB_NOSYNC | MDB_WRITEMAP
 */
void M1Store::StorageStatic::storeSetUp(bool p_reset){
    M1_FUNC_ENTRY(g_cat_store, QString("Store set-up %1").arg(p_reset ? " (with reset)" : ""))

    // LMDB return code (for use with return code test macros)
    int l_rc;
    initMmapConstants();

    // ------------------------------------ Directory creation -------------------------------------------------------------------------
    // create data directory if not exists
    if( !fs::is_directory(M1Store::STORE_DATA_PATH) ) {
        qCDebug(g_cat_store) << QString("Data directory [%1] does not exist - creating it").arg(M1Store::STORE_DATA_PATH);
        fs::create_directory(M1Store::STORE_DATA_PATH);
    }
    cm_lmdb_dir = fs::path(M1Store::STORE_DATA_PATH) / fs::path(M1Store::STORE_LMDB_DIR);
    // path to item mmap() file
    // cm_mmap_filepath_items = fs::path(M1Store::STORE_DATA_PATH) / fs::path(M1Store::LMDB_ITEM_MMAP_FILE);

    // ------------------------------------ Store reset -------------------------------------------------------------------------
    // if the reset flag has been passed to the function --> reset all storage elements
    if(p_reset){
        qCDebug(g_cat_store_mmap) << QString("Resetting storage (p_reset = true)");
        // erase LMDB files
        fs::remove_all(cm_lmdb_dir);

        clearMmapFiles();

        // archive (snapshot, log, dirty marker)
        M1Store::Archive::wipe();
    }
    // crash recovery, step 1: restore the session snapshot (before LMDB and the mmap() areas are opened)
    else if(M1Store::Archive::crashDetected())
        M1Store::Archive::restoreSnapshot();

    // create LMDB storage path if not exists (placed here bc of the remove_all() above, in case of reset)
    if( !fs::is_directory(cm_lmdb_dir)) {
        qCDebug(g_cat_store) << QString("LMDB directory [%1] does not exist - creating it\n").arg(cm_lmdb_dir.c_str());
        fs::create_directory(cm_lmdb_dir);
    }

    // ------------------------------------ LMDB set-up -------------------------------------------------------------------------
    qCDebug(g_cat_store) << QString("Opening LMDB environment in [%1]").arg(cm_lmdb_dir.c_str());
    // open LMDB environment
    E(mdb_env_create(&cm_lmdb_env));
    E(mdb_env_set_maxreaders(cm_lmdb_env, 1));
    E(mdb_env_set_maxdbs(cm_lmdb_env, 2));

    // 16 Gb Maximum Db size
    E(mdb_env_set_mapsize(cm_lmdb_env, LMDB_MAX_SIZE));

    // open LMDB env and assign its directory (l_env_dir)
    E(mdb_env_open(cm_lmdb_env, cm_lmdb_dir.c_str(), MDB_NOSYNC | MDB_WRITEMAP, 0664));

    MDB_txn* l_txn;
    E(mdb_txn_begin(cm_lmdb_env, NULL, 0, &l_txn));

    // test the existence of string db and creates it if absent
    qCDebug(g_cat_store) << QString("Testing existence of table [%1] ... ").arg(M1Store::LMDB_STRING_DB);
    bool l_not_found = (mdb_dbi_open(l_txn, M1Store::LMDB_STRING_DB, 0, &cm_dbi_string) == MDB_NOTFOUND);
    if(l_not_found){
        E(mdb_dbi_open(l_txn, M1Store::LMDB_STRING_DB, MDB_CREATE , &cm_dbi_string));
    }
    qCDebug(g_cat_store) << QString(l_not_found ? "does not exist --> creating it" : "exists");

    // test the existence of util db and creates it if absent
    qCDebug(g_cat_store) << QString("Testing existence of table [%1] ... ").arg(M1Store::LMDB_UTIL_DB);
    l_not_found = (mdb_dbi_open(l_txn, M1Store::LMDB_UTIL_DB, 0, &cm_dbi_util) == MDB_NOTFOUND);
    qCDebug(g_cat_store) << QString(l_not_found ? "does not exist --> creating it" : "exists");

    if(l_not_found){
        // create util table if not found and store 0 counters
        E(mdb_dbi_open(l_txn, M1Store::LMDB_UTIL_DB, MDB_CREATE , &cm_dbi_util));
        saveUtilities(l_txn);
    }
    else loadUtilites(l_txn);

    // commit transaction
    E(mdb_txn_commit(l_txn));

    // the segment count has just been loaded --> excluded upper bound of the current segment
    // (previously left at its initMmapConstants() value, i.e. correct only for a 1-segment store)
    cm_item_next_upper_excluded = cm_items_per_mmap_segment * cm_item_mmap_next_seg_id;

    // ------------------------------------ mmap() set-up -------------------------------------------------------------------------
    // mmap() init
    qCDebug(g_cat_store_mmap) << QString("mmap() init ... ");

    // items
    openItemsMmap();

    // specials
    openSpecialsMmap();

    // crash recovery, step 2: replay the complete transactions of the archive log (no-op if no recovery is in progress)
    M1Store::Archive::replayLog();

    // ------------------------------------ rest of init -------------------------------------------------------------------------
    // suspend logging for the task below
    M1Env::EnvStatic::setSilentMode(true);

    // pre-load special items associative arrays (menmonic --> SpecialItem* and ItemID --> SpecialItem*)
    for(SpecialItemID i = 0; i<cm_next_special; i++){
        SpecialItem* l_slot = getSpecialItemPointer(i);
        qCDebug(g_cat_silence) << QString("Special: [%2] %1 ---> 0x%3 / 0b%4")
                                      .arg(l_slot->mnemonic())
                                      .arg(i, 4, 16, QChar('0'))
                                      .arg(l_slot->itemId(), 16, 16, QChar('0'))
                                      .arg(l_slot->flags(), 64, 2, QChar('0'));
        cm_mnemonic_to_special[l_slot->mnemonic()] = l_slot;
        if(l_slot->itemId() != M1Env::G_VOID_ITEM_ID) cm_item_id_to_special[l_slot->itemId()] = l_slot;
    }
    dbgSpecialDump();
    M1Env::EnvStatic::setSilentMode(false);

    // graph creation (empty graph) and version upgrades. Done after the special items maps pre-loading above
    // because the upgrade methods retrieve items created by earlier versions through their mnemonics
    if(cm_next_special == 0)
        initBaseGraph();
    upgradeGraph();

    M1Env::EnvStatic::setSilentMode(true);
    // special items ID constants
    qCDebug(g_cat_store) << "set SpecialItemID constants";
    M1Env::GraphInit::set_pseudo_constants();
    M1Env::GraphInit::dbg_dump_pseudo_constants();
    // hand-written data migrations of the versions crossed by upgradeGraph() (need the constants above)
    runDataMigrations();

    // re-allow logging
    M1Env::EnvStatic::setSilentMode(false);

    // icon paths reset to their source-code values (m1A_constants.h), then icons
    int l_icons_changed = M1Env::GraphInit::refresh_icon_paths();
    if(l_icons_changed > 0) qCDebug(g_cat_store) << QString("%1 icon path(s) updated from the source code").arg(l_icons_changed);
    loadIcons();

    // archive log: snapshot + empty log + dirty marker, then all further updates must be done within transactions
    M1Store::Archive::startSession();

    qCDebug(g_cat_store) << "storage environment set-up complete";

    M1_FUNC_EXIT
}

/**
 * @brief Shuts down LMDB environment and mmap() areas for items and specials
 */
void M1Store::StorageStatic::storeShutDown(){
    M1_FUNC_ENTRY(g_cat_tmp_spotlight, "Store shut down")
    Q_ASSERT_X( cm_lmdb_env != nullptr, "Storage::close()", "LMDB env must be initialized");

    // LMDB return code (for use with return code test macros)
    int l_rc;

    saveUtilities(nullptr);

    // archive log: everything made durable, log and dirty marker deleted
    M1Store::Archive::endSession();

    // set debug categories to just allow g_cat_silence (= "dump")
    M1Env::EnvStatic::setSilentMode(true);

    MDB_stat l_mst;
    E(mdb_env_stat(cm_lmdb_env, &l_mst));
    qCDebug(g_cat_silence) << QString("--------------------- Env stats ----------------------------");
    qCDebug(g_cat_silence) << QString("B+tree depth:   %1").arg(l_mst.ms_depth);
    qCDebug(g_cat_silence) << QString("Branch pages:   %1").arg(l_mst.ms_branch_pages);
    qCDebug(g_cat_silence) << QString("Leaf pages:     %1").arg(l_mst.ms_leaf_pages);
    qCDebug(g_cat_silence) << QString("Overflow pages: %1").arg(l_mst.ms_overflow_pages);
    qCDebug(g_cat_silence) << QString("Total entries:  %1").arg(l_mst.ms_entries);

    // stats for Util and Strings
    // initiate transaction
    MDB_txn* l_txn;
    E(mdb_txn_begin(cm_lmdb_env, NULL, MDB_RDONLY, &l_txn));

    E(mdb_stat(l_txn, cm_dbi_util, &l_mst));
    qCDebug(g_cat_silence) << QString("--------------------- Util stats ---------------------------");
    qCDebug(g_cat_silence) << QString("B+tree depth:   %1").arg(l_mst.ms_depth);
    qCDebug(g_cat_silence) << QString("Branch pages:   %1").arg(l_mst.ms_branch_pages);
    qCDebug(g_cat_silence) << QString("Leaf pages:     %1").arg(l_mst.ms_leaf_pages);
    qCDebug(g_cat_silence) << QString("Overflow pages: %1").arg(l_mst.ms_overflow_pages);
    qCDebug(g_cat_silence) << QString("Total entries:  %1").arg(l_mst.ms_entries);
    E(mdb_stat(l_txn, cm_dbi_string, &l_mst));
    qCDebug(g_cat_silence) << QString("--------------------- String stats -------------------------");
    qCDebug(g_cat_silence) << QString("B+tree depth:   %1").arg(l_mst.ms_depth);
    qCDebug(g_cat_silence) << QString("Branch pages:   %1").arg(l_mst.ms_branch_pages);
    qCDebug(g_cat_silence) << QString("Leaf pages:     %1").arg(l_mst.ms_leaf_pages);
    qCDebug(g_cat_silence) << QString("Overflow pages: %1").arg(l_mst.ms_overflow_pages);
    qCDebug(g_cat_silence) << QString("Total entries:  %1").arg(l_mst.ms_entries);

    // commit transaction
    E(mdb_txn_commit(l_txn));

#if CMAKE_BUILD_TYPE == Debug
    // dbgDump();
#endif
    M1Env::EnvStatic::setSilentMode(false);

    // close LMDB env
    mdb_dbi_close(cm_lmdb_env, cm_dbi_util);
    mdb_dbi_close(cm_lmdb_env, cm_dbi_string);
    mdb_env_close(cm_lmdb_env);

    // just to be sure
    M1Store::StorageStatic::mmapSync();

    // unmap areas
    qCDebug(g_cat_tmp_spotlight) << QString("close mmap");
    closeMmapAreas();

    qCDebug(g_cat_tmp_spotlight) << QString("Storage environment closed");
    M1_FUNC_EXIT
}

/**
 * @brief Creation of a version 1 graph (called only if the graph is empty)
 *
 * Creates the basic structure of the graph root and associated nodes (Home, me, inboxes, ...) + basic types (ISA, ITO, etc.)
 */
void M1Store::StorageStatic::initBaseGraph(){
    M1_FUNC_ENTRY(g_cat_store, QString("Creating version 1 graph"))
    M1Env::GraphInit::init_base();

    M1Store::StorageStatic::mmapSync();
    cm_current_version = 1;
    M1_FUNC_EXIT
}

/**
 * @brief Brings the graph from its current version up to M1Env::GraphInit::GRAPH_LATEST_VERSION
 *
 * Calls the generated M1Env::GraphInit::v_xx_to_yy() methods (through M1Env::GraphInit::upgrade_step()) one after the other.
 * A version of 0 (graphs created before versioning) is considered to be version 1. The new version number is
 * made durable by M1Store::Archive::startSession() (saveUtilities()), called later in storeSetUp()
 */
void M1Store::StorageStatic::upgradeGraph(){
    M1_FUNC_ENTRY(g_cat_store, QString("Graph version upgrade from version %1 to %2").arg(cm_current_version).arg(M1Env::GRAPH_LATEST_VERSION))
    if(cm_current_version == 0)
        cm_current_version = 1;

    if(cm_current_version > M1Env::GRAPH_LATEST_VERSION)
        qCWarning(g_cat_store) << QString("Graph version (%1) is more recent than the latest version known to this code (%2)")
                                      .arg(cm_current_version).arg(M1Env::GRAPH_LATEST_VERSION);

    cm_upgraded_from = cm_current_version;
    while(cm_current_version < M1Env::GRAPH_LATEST_VERSION){
        qCDebug(g_cat_silence) << QString("Graph upgrade: version %1 --> %2").arg(cm_current_version).arg(cm_current_version + 1);
        M1Env::GraphInit::upgrade_step(cm_current_version);
        M1Store::StorageStatic::mmapSync();
        incrementCurrentVersion();
    }
    M1_FUNC_EXIT
}

/**
 * @brief runs the hand-written data migrations (M1Env::GraphInit::data_migration_step(), see g_data_migrations in
 * gen_graph_init.py) of the versions crossed by upgradeGraph()
 *
 * Called by storeSetUp() after set_pseudo_constants() and before Archive::startSession(): like the version number, the
 * migrated data only become durable with the session start (a crash before it --> upgrade + migrations done again).
 * Migrations must therefore be idempotent
 */
void M1Store::StorageStatic::runDataMigrations(){
    for(unsigned int l_v = cm_upgraded_from + 1; l_v <= cm_current_version; l_v++){
        qCDebug(g_cat_silence) << QString("Graph upgrade: data migration of version %1").arg(l_v);
        M1Env::GraphInit::data_migration_step(l_v);
    }
    cm_upgraded_from = cm_current_version;
    M1Store::StorageStatic::mmapSync();
}

/**
 * @brief Registers a data migration written in a higher layer (e.g. TEI), which this layer cannot call directly. To be
 * called before storeSetUp()
 * @param p_version the graph version it leads to (its entry in g_data_migrations calls runRegisteredMigration())
 * @param p_migration the migration (idempotent, see runDataMigrations())
 */
void M1Store::StorageStatic::registerDataMigration(const unsigned int p_version, std::function<void()> p_migration){
    cm_registered_migrations[p_version] = std::move(p_migration);
}

/**
 * @brief Runs the registered data migration of a version. None registered (executables without the TEI layer, whose stores
 * hold no TEI data): warning only
 * @param p_version the graph version
 */
void M1Store::StorageStatic::runRegisteredMigration(const unsigned int p_version){
    const auto l_it = cm_registered_migrations.find(p_version);
    if(l_it == cm_registered_migrations.end())
        qCWarning(g_cat_store) << QString("No data migration registered for graph version %1").arg(p_version);
    else l_it->second();
}

/**
 * @brief M1Store::Storage::loadIcons
 */
void M1Store::StorageStatic::loadIcons(){
    M1_FUNC_ENTRY(g_cat_store, "setting up Special Item QIcon list")

    for(QString& l_icon_path: cm_icon_path){
        QIcon* l_icon = new QIcon(l_icon_path);
        Q_ASSERT_X( !l_icon->isNull(), "Storage::loadIcons()",
                   QString("Icon [%1] failed to load").arg(l_icon_path).toUtf8());
        cm_type_icon.append(l_icon);
    }

    M1_FUNC_EXIT
}

/**
 * @brief Sets the icon path of a special item (saved with the other icon paths at shutdown, see saveUtilities())
 *
 * Used at each launch, before loadIcons(), to bring the stored paths in line with the source code (see GraphInit::refresh_icon_paths()).
 * @param p_mnemonic mnemonic of the special item (nothing is done if it does not exist)
 * @param p_icon_path the new icon path
 * @return true if the stored path was changed
 */
bool M1Store::StorageStatic::setIconPath(const char* p_mnemonic, const char* p_icon_path){
    if(!menmonic_exists(p_mnemonic)) return false;
    const SpecialItemID l_si_id = getSpecialID(p_mnemonic);
    if(l_si_id >= cm_icon_path.size() || cm_icon_path[l_si_id] == QString(p_icon_path)) return false;
    qCDebug(g_cat_store) << QString("Icon path of [%1]: %2 --> %3").arg(p_mnemonic, cm_icon_path[l_si_id], p_icon_path);
    cm_icon_path[l_si_id] = QString(p_icon_path);
    return true;
}

/**
 * @brief M1Store::Storage::appendDefaultIcon
 */
void M1Store::StorageStatic::appendDefaultIcon(){cm_type_icon.append(new QIcon(M1Env::FOLDER_ICON_PATH));}

/**@}*/ //end of StoreOpenClose

/**
 * \defgroup StoreAccess Access to Storage Data Items
 * \ingroup STORE
 */
/**@{*/

/**
 * @brief Mnemonic --> SpecialItem pointer in mmap() area
 *
 * find the SpecialItemID corresponding to the mnemonic using cm_mnemonic_to_special then call getSpecialSlotPointer(SpecialItemID)
 *
 * @param p_mnemonic the mnemonic
 * @return the pointer
 */
M1Store::SpecialItem* M1Store::StorageStatic::getSpecialItemPointer(const char* p_mnemonic){
    M1_FUNC_ENTRY(g_cat_store, QString("getSpecialItemPointer from mnemonic: %1").arg(p_mnemonic))
    Q_ASSERT_X(menmonic_exists(p_mnemonic), "Storage::getSpecialItemPointer()", (QString("Missing mnemonic: %1").arg(p_mnemonic)).toUtf8());

    M1Store::SpecialItem* l_ret = cm_mnemonic_to_special.at(p_mnemonic);

    M1_FUNC_EXIT
    return l_ret;
}
/**
 * @brief M1Store::Storage::menmonic_exists
 * @param p_mnemonic
 * @return
 */
bool M1Store::StorageStatic::menmonic_exists(const char* p_mnemonic){
    M1_FUNC_ENTRY(g_cat_store, QString("Check existence of mnemonic: %1").arg(p_mnemonic))
    bool l_ret = cm_mnemonic_to_special.find(p_mnemonic) != cm_mnemonic_to_special.end();
    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief ItemID --> SpecialItem pointer corresponding to it (if any)
 *
 * triggers an error if not found
 *
 * @param p_item_id the ItemID
 * @return the pointer
 */
M1Store::SpecialItem* M1Store::StorageStatic::getSpecialItemPointer(const ItemID p_item_id){
    M1_FUNC_ENTRY(g_cat_store, QString("getSpecial from ItemID: 0x%1").arg(p_item_id, 16, 16, QChar('0')))
    SpecialItem* l_ret = M1Store::SpecialItem::cm_dummy;

    if(auto l_search = cm_item_id_to_special.find(p_item_id); l_search != cm_item_id_to_special.end())
        l_ret = l_search->second;

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief initialize a new special item in the mmap() area and allocates a new SpecialItemID
 * @param p_item_id the correspoinding item, if any, or G_VOID_ITEM_ID
 * @param p_flags flags for the new special item
 * @param p_mnemonic mnemonic for th new special item
 * @return pointer to the new special item
 */
M1Store::SpecialItem* M1Store::StorageStatic::getNewSpecialWithItem(
    const ItemID p_item_id,
    const FlagField p_flags,
    const char* p_mnemonic,
    const char* p_icon_path,
    const char* p_label
    // SpecialItemID* p_siid_var
    ){
    M1_FUNC_ENTRY(g_cat_store, QString("Creating special item [%1]%2 Icon: %3")
                    .arg(p_mnemonic)
                    .arg((p_item_id == G_VOID_ITEM_ID) ? " (item-less)" : " (associated to supplied Item)")
                    .arg((p_icon_path == nullptr) ? "<none>" : p_icon_path))

    // archive log (before-image of the new slot)
    M1Store::Archive::touchSpecial(cm_next_special);
    // gets the pointer
    M1Store::SpecialItem* l_ret = getSpecialItemPointer(cm_next_special);
    // sets the attributes, including the new SpecialItemID
    l_ret->setAttr(p_item_id, cm_next_special, p_flags, p_mnemonic, p_label);
    // increments top special item ID
    cm_next_special += 1;
    // update the mnemonic --> SpecialItem* map
    cm_mnemonic_to_special[p_mnemonic] = l_ret;
    cm_item_id_to_special[p_item_id] = l_ret;

    // add icon to cm_type_icon, which is a SpecialItemID --> QIcon array
    if(p_icon_path != nullptr)
        cm_icon_path.append(p_icon_path);
        // cm_type_icon.append(QIcon(p_icon_path));
    else
        cm_icon_path.append(M1Env::UNKOWN_ICON_PATH);
        // cm_type_icon.append(QIcon(M1Env::UNKOWN_ICON_PATH));

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief initialize an item-less new special item in the mmap() area and allocates a new SpecialItemID
 * @param p_flags flags for the new special item
 * @param p_mnemonic mnemonic for th new special item
 * @return pointer to the new special item
 */
M1Store::SpecialItem* M1Store::StorageStatic::getNewSpecialNoItem(
    const FlagField p_flags,
    const char* p_mnemonic,
    const char* p_icon_path,
    const char* p_label
    // SpecialItemID* p_siid_var
    ){
    // calls newSpecial() with G_VOID_ITEM_ID is ItemID
    // return getNewSpecialWithItem(G_VOID_ITEM_ID, p_flags | SI_HAS_NO_ITEM, p_mnemonic, p_icon_path, p_siid_var);
    return getNewSpecialWithItem(G_VOID_ITEM_ID, p_flags | SI_HAS_NO_ITEM, p_mnemonic, p_icon_path, p_label);
}

/**
 * @brief Creates a pair of reciprocal item-less type special items
 *
 * Does not return anything, contrary to the other newSpecial() variants
 *
 * @param p_flags flags for both
 * @param p_mnemonic_1 first mnemonic
 * @param p_mnemonic_2 second mnemonic
 */
void M1Store::StorageStatic::getNewSpecialWithReciprocal(
    const FlagField p_flags,
    const char* p_mnemonic_1,
    const char* p_icon_path_1,
    // SpecialItemID* p_siid_var_1,
    const char* p_mnemonic_2,
    const char* p_icon_path_2,
    // SpecialItemID* p_siid_var_2,
    const FlagField p_flags_2,
    const char* p_label_1,
    const char* p_label_2){
    M1_FUNC_ENTRY(g_cat_store, QString("Creating reciprocal item-less special items [%1] and [%2]")
                                .arg(p_mnemonic_1)
                                .arg(p_mnemonic_2))

    // forces the flag SI_HAS_RECIPROCAL for both
    M1Store::SpecialItem* l_s1 = getNewSpecialNoItem(p_flags | SI_HAS_RECIPROCAL, p_mnemonic_1, p_icon_path_1, p_label_1);
    M1Store::SpecialItem* l_s2 = getNewSpecialNoItem(p_flags_2 | SI_HAS_RECIPROCAL, p_mnemonic_2, p_icon_path_2, p_label_2);

    // iondicate that both are reciprocal of each other
    M1Store::Archive::touchSpecial(l_s1->specialId());
    M1Store::Archive::touchSpecial(l_s2->specialId());
    l_s1->setReciprocal(l_s2->specialId());
    l_s2->setReciprocal(l_s1->specialId());

    M1_FUNC_EXIT
}

/**
 * @brief mnemonic to SpecialItemID
 * @param p_mnemonic the mnemonic
 * @return SpecialItemID for this mnemonic
 */
M1Store::SpecialItemID M1Store::StorageStatic::getSpecialID(const char* p_mnemonic){
    M1_FUNC_ENTRY(g_cat_store, QString("Mnemonic: %1").arg(p_mnemonic))
    Q_ASSERT_X(cm_mnemonic_to_special.find(p_mnemonic) != cm_mnemonic_to_special.end(),
               "Storage::getSpecialID()", (QString("Missing mnemonic: %1").arg(p_mnemonic)).toUtf8());

    M1_FUNC_EXIT
    return cm_mnemonic_to_special.at(p_mnemonic)->specialId();
}

/**
 * @brief M1Store::Storage::getQIcon
 * @param p_si_id
 * @return
 */
QIcon* M1Store::StorageStatic::getQIcon(SpecialItemID p_si_id){
    M1_FUNC_ENTRY(g_cat_store, QString("Get Icon for [%1]").arg(getSpecialItemPointer(p_si_id)->mnemonic()))

    static QIcon* l_unknown_icon = new QIcon(M1Env::UNKOWN_ICON_PATH);

    QIcon* l_ret = nullptr;
    if(p_si_id == M1Env::G_VOID_SI_ID)
        // return "Unknown" Icon if no valid p_si_id was provided
        l_ret = l_unknown_icon;
    else
        // otherwise, return appropriate QIcon pointer
        l_ret = cm_type_icon[p_si_id];

    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief M1Store::Storage::getSelectableEdgeTypes
 * @return
 */
QList<M1Store::SpecialItem*>& M1Store::StorageStatic::getSelectableEdgeTypes(){
    M1_FUNC_ENTRY(g_cat_store, QString("Get list of selectable edge types"))
    static QList<M1Store::SpecialItem*> l_ret_edges;

    l_ret_edges.clear();
    for(M1Env::SpecialItemID l_special_id = 0; l_special_id < cm_next_special; l_special_id++){
        M1Store::SpecialItem* l_special_item = getSpecialItemPointer(l_special_id);
        if((l_special_item->flags() & M1Env::SI_IS_SELECTABLE) && (l_special_item->flags() & M1Env::SI_EDGE_TYPE)) l_ret_edges.append(l_special_item);
    }

    M1_FUNC_EXIT
    return l_ret_edges;
}
/**
 * @brief M1Store::Storage::getSelectableVertexTypes
 * @return
 */
QList<M1Store::SpecialItem*>& M1Store::StorageStatic::getSelectableVertexTypes(){
    M1_FUNC_ENTRY(g_cat_store, QString("Get list of selectable vertex types"))
    static QList<M1Store::SpecialItem*> l_ret_vertices;

    l_ret_vertices.clear();
    for(M1Env::SpecialItemID l_special_id = 0; l_special_id < cm_next_special; l_special_id++){
        M1Store::SpecialItem* l_special_item = getSpecialItemPointer(l_special_id);
        qCDebug(g_cat_store) << l_special_item->mnemonic()
                 << (l_special_item->flags() & M1Env::SI_IS_SELECTABLE)
                 << (l_special_item->flags() & M1Env::SI_EDGE_TYPE)
                 << ((l_special_item->flags() & M1Env::SI_IS_SELECTABLE) && !(l_special_item->flags() & M1Env::SI_EDGE_TYPE));
        if((l_special_item->flags() & M1Env::SI_IS_SELECTABLE) && !(l_special_item->flags() & M1Env::SI_EDGE_TYPE)) l_ret_vertices.append(l_special_item);
    }

    M1_FUNC_EXIT
    return l_ret_vertices;
}
/**
 * @brief M1Store::Storage::getFieldTypes
 * @return list of field types (special items with SI_FIELD_TYPE set), for the "fields" tab combo
 */
QList<M1Store::SpecialItem*>& M1Store::StorageStatic::getFieldTypes(){
    M1_FUNC_ENTRY(g_cat_store, QString("Get list of field types"))
    static QList<M1Store::SpecialItem*> l_ret_fields;

    l_ret_fields.clear();
    for(M1Env::SpecialItemID l_special_id = 0; l_special_id < cm_next_special; l_special_id++){
        M1Store::SpecialItem* l_special_item = getSpecialItemPointer(l_special_id);
        if(l_special_item->flags() & M1Env::SI_FIELD_TYPE) l_ret_fields.append(l_special_item);
    }

    M1_FUNC_EXIT
    return l_ret_fields;
}
/**@}*/ //end of StoreAccess
