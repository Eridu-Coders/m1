#include <QApplication>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include "m1D_main_window.h"
#include "m1A_env.h"
#include "m1C_tei_interface.h"
#include "m1B_json_interface.h"
#include "m1B_store.h"
#include "m1B_graph_init.h"
#include "m1C_interp.h"
#include "m1B_archive.h"

#include <QMessageBox>
#include <QTimer>

#include <boost/program_options.hpp>
#include <string>
#include <iostream>

namespace po = boost::program_options;

Q_LOGGING_CATEGORY(g_cat_main, "m1_main")
Q_LOGGING_CATEGORY(g_cat_tmp_spotlight, "tmp.spotlight")
Q_LOGGING_CATEGORY(g_cat_tmp_debug, "tmp_debug")

// cloc count
// cloc --by-file-by-lang --exclude-content="M1Env::GraphInit::init_base()" --include-lang=C++,"C/C++ Header",Python --fullpath --not-match-d='^build.*|.*stringcase.*' *

/*
void loadEnoch();
int loadGita();
bool loadTei1(bool p_validate=false);
*/

int main(int argc, char *argv[])
{
    // printf("Xa\n");
    po::options_description l_desc("Allowed options");
    // printf("Xb\n");
    // std::vector<std::string> l_fuck;
    l_desc.add_options()
        ("help,h", "produce help message")
        //("load-json,j", "Load a json file (Old Plato Republic style)")
        ("load-tei-1,b", "Load a TEI file - Bhagavad Gita Style")
        ("load-tei,t", po::value<std::string>(), "Load a TEI XML file - Generic Style")
        // ("load-tei-2,q", "Load a TEI file - Plato Perseus Style - with EMBEDDED <w> tags")
        // ("load-tei-3,p", "Load a TEI file - Plato Perseus Style - with SEPARATE <w> tags")
        ("reset,r", "Reset (empty) storage")
        ("repair-edge-origins", "Repair the full edges whose origin is not the owner of the ring they are in (drag & drop bug of 2026-11-30), then exit")
        ("archive-selftest", po::value<std::string>(), "(developer, on a COPY of the storage only) archive log crash test: 'crash', then 'check'; rollback test: 'rollback', then 'rbcheck'")
        // ("qmljsdebugger", po::value<std::vector<std::string>>(&l_fuck), "Fuck")
        ;
    // printf("X\n");
    po::variables_map l_program_options_vm;
    // printf("Xc\n");
    try{
        // printf("Y\n");
        po::store(po::parse_command_line(argc, argv, l_desc), l_program_options_vm);
        // printf("Z\n");
        po::notify(l_program_options_vm);
        // printf("T\n");

        if(l_program_options_vm.count("reset")) std::cout << "reset option detected" << std::endl;
        if(l_program_options_vm.count("load-tei-1")) std::cout << "load-tei-1 option detected" << std::endl;
        if(l_program_options_vm.count("load-tei")) std::cout << "load-tei option detected" << std::endl;
        //if(l_program_options_vm.count("load-tei-2")) std::cout << "load-tei-2 option detected" << std::endl;
        //if(l_program_options_vm.count("load-tei-2")) std::cout << "load-tei-3 option detected" << std::endl;
        //if(l_program_options_vm.count("load-json")) std::cout << "load-json option detected" << std::endl;
        // if(l_program_options_vm.count("qmljsdebugger")) std::cout << l_fuck.at(0) << std::endl;
        // printf("U\n");
    } catch ( po::error& e){
        std::cout << e.what();
        return 1;
    }

    M1Env::EnvStatic::init();
    M1Env::EnvStatic::setNormalFilter("*.debug=true\n"
                                        "store.*=false\n"
                                        "lv0.*=false\n"
                                        "lv1.*=false\n"
                                        "lv2.*=false\n"
                                        // "lv2.g_cat_lv2_constructors=true\n"
                                        "qt.*.debug=false");

    M1_FUNC_ENTRY(g_cat_main, QString("App starts"))

    if(l_program_options_vm.count("help")) {
        std::cout << l_desc << "\n";
        return 1;
    }

    // screen logging excluded categories
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv0.item_type");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv0.special_item");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv0.members_access");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv1.members_access");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv2.constructors");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv2.members_access");
    // M1Store::EnvStatic::addExcludeCatergoryForScreen("lv2.iterators");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("lv2.test");
    M1Store::EnvStatic::addExcludeCatergoryForScreen("store.storage");

    // data migrations of the C layer (see g_data_migrations in gen_graph_init.py)
    M1Store::StorageStatic::registerDataMigration(4, &M1MidPlane::TEIInterface::migrateToGuids);

    if(l_program_options_vm.count("reset")) M1Store::StorageStatic::storeSetUp(true);
    else M1Store::StorageStatic::storeSetUp(false);

    M1Env::EnvStatic::setNormalFilter("*.debug=true\n"
                                        "store.*=false\n"
                                        "lv0.*=false\n"
                                        "lv1.*=false\n"
                                        "lv2.*=false\n"
                                        // "lv2.type_iterators=true\n"
                                        "interp.*=false\n"
                                        // "interp.drag=true\n"
                                        "tree_display=false\n"
                                        "passages_panel=false\n"
                                        "main_window=false\n"
                                        // "tei_interface=false\n"
                                        "tree_row=false\n"
                                        "qt.*.debug=false\n");
    M1Env::EnvStatic::setTmpDebug(false);

    M1MidPlane::Interp::init();
    M1UI::TreeRow::init();

    M1Store::JsonInterface::init();

    // bulk imports are not logged: if one crashes, recovery returns to the state before it.
    // A new snapshot (including the imported data) is taken at the end (Archive::resume())
    if(l_program_options_vm.count("repair-edge-origins")){
        QStringList l_report;
        int l_count;
        {
            M1Store::Transaction l_archive_tx("Repair of edge origins");
            l_count = M1Store::Item_lv2::repairAllRingOrigins(l_report);
        }
        for(const QString& l_line : l_report) std::cout << l_line.toStdString() << std::endl;
        std::cout << l_count << " edge(s) repaired" << std::endl;
        M1Store::StorageStatic::storeShutDown();
        return 0;
    }
    if(l_program_options_vm.count("archive-selftest"))
        return M1Store::Archive::selfTest(QString::fromStdString(l_program_options_vm["archive-selftest"].as<std::string>()));

    const bool l_import = l_program_options_vm.count("load-tei-1") || l_program_options_vm.count("load-tei");
    if(l_import) M1Store::Archive::suspend();

    // if(l_program_options_vm.count("load-json")){
    //     try{
    //         std::cout << "Loading JSON file ..." << std::endl;
    //         M1Store::JsonInterface::loadJson("../republic.json");
    //         qCDebug(g_cat_main).noquote() << "End of JSON loading";
    //         // std::_Exit(0);
    //     }
    //     catch(const M1Env::M1Exception& e){
    //         qCDebug(g_cat_main).noquote() << "JSON load error" << e.code() << e.message();
    //         return 1;
    //     }
    // }
    if(l_program_options_vm.count("load-tei-1")){
        try{
            std::cout << "Loading TEI file (Gita Style) ..." << std::endl;
            M1MidPlane::TEIInterface::loadTei1("../gitaDnl/bg_final_ex.xml");
            qCDebug(g_cat_main).noquote() << "End of TEI XML (1) loading";
            // std::_Exit(0);
        }
        catch(const M1Env::M1Exception& e){
            qCDebug(g_cat_main).noquote() << "TEI (1) load error" << e.code() << e.message();
            return 1;
        } // std::string fileName = vm["template"].as<std::string>();
    }
    if(l_program_options_vm.count("load-tei")){
        // std::string fileName = l_program_options_vm["load-tei"].as<std::string>();
        try{
            QString l_file_name = QString::fromStdString(l_program_options_vm["load-tei"].as<std::string>());
            qCDebug(g_cat_main).noquote() << "TEI XML loading file:" << l_file_name;
            M1MidPlane::TEIInterface::loadTeiGeneric(l_file_name);
            // std::_Exit(0);
        }
        catch(const M1Env::M1Exception& e){
            qCDebug(g_cat_main).noquote() << "TEI XML load error" << e.code() << e.message();
            // also on stdout: debug output is not visible in release builds
            std::cout << "TEI XML load error " << e.code() << ": " << e.message().toStdString() << std::endl;
            return 1;
        } // std::string fileName = vm["template"].as<std::string>();
    }
    // if(l_program_options_vm.count("load-tei-2")){
    //     try{
    //         std::cout << "Loading TEI file (Plato style) ..." << std::endl;
    //         M1MidPlane::TEIInterface::loadTei2("../../Greek_Translation_alignment_claude/PR05_emb.xml");
    //         qCDebug(g_cat_main).noquote() << "End of TEI (2) XML loading";
    //         // std::_Exit(0);
    //     }
    //     catch(const M1Env::M1Exception& e){
    //         qCDebug(g_cat_main).noquote() << "TEI load (2) error" << e.code() << e.message();
    //         return 1;
    //     }
    // }
    // if(l_program_options_vm.count("load-tei-3")){
    //     try{
    //         std::cout << "Loading TEI file (Plato style with embedded <w>) ..." << std::endl;
    //         M1MidPlane::TEIInterface::loadTei3("../../Greek_Translation_alignment_claude/PR05_emb.xml");
    //         qCDebug(g_cat_main).noquote() << "End of TEI (3) XML loading";
    //         // std::_Exit(0);
    //     }
    //     catch(const M1Env::M1Exception& e){
    //         qCDebug(g_cat_main).noquote() << "TEI load (3) error" << e.code() << e.message();
    //         return 1;
    //     }
    // }

    if(l_import) M1Store::Archive::resume();

    // C-level startup tasks (e.g. stale AI chats closed)
    M1MidPlane::Interp::startupTasks();

    // qCDebug(g_cat_main).noquote() << "Testing g_re_final_p: " << QString("भोगिनः। विष्णोश्चलति तद्भोगोऽत्यतीव हरितोषणम् इति पाद्मे।</p>").replace(g_re_final_p, "");

    // throw M1Env::M1Exception("", 0);
    QApplication a(argc, argv);

    M1UI::MainWindow w;
    w.show();

    // crash recovery report (if the previous session did not end normally)
    if(!M1Store::Archive::recoveryReport().isEmpty()){
        std::cout << M1Store::Archive::recoveryReport().toStdString() << std::endl;
        QTimer::singleShot(0, &w, [&w](){
            QMessageBox::information(&w, "Crash recovery", M1Store::Archive::recoveryReport());
        });
    }
    int l_ret = a.exec();
    w.purge();

    M1Store::StorageStatic::storeShutDown();
    qCDebug(g_cat_tmp_spotlight) << "Final Debug Message";
    M1_FUNC_EXIT
    M1Env::EnvStatic::close();
    M1Env::EnvStatic::setDebug_extra();

    printf("Hurrah! No Core Dump ... Returning %d\n", l_ret);
    return l_ret;
}

/** \mainpage The M1 Project
 * \image html ShankhaChakra.png
 * # Introduction
 *
 * This project, which is still unnamed, aims to create a software suite to help the Vaishnava scholar write _Bhashyas_
 * (commentaries) on ancient texts. Specifically, the goal is to preserve the links inherent in the quotations within
 * each _Bhashya_ while retaining the ease of use of WYSIWIG tools like Microsoft Word and other wordprocessors.
 *
 * At its core is a graph database (NOSQL) which is a natural fit for the graph of quotations inherent in all _Bhashyas_
 * taken as a whole. The interface gives access to the texts both in a graph-structured way (left-hand panel on the
 * screenshot below) and in a WYSIWIG fashion (right-hand panel).
 *
 * \image html m1_Screenshot_01.png
 *
 * # Installation
 *
 * # Naming
 *
 * For the moment, the software goes under the temporary moniker "m1". In due course, a suitable name should be chosen.
 *
 * # Installation
 *
 * ## Prerequisites
 *
 * Linux is strongly recommended as a development platform for m1; Specifically [Ubuntu](https://en.wikipedia.org/wiki/Ubuntu)
 * or its derivatives ([mint](https://en.wikipedia.org/wiki/Linux_Mint), etc.)
 *
 * ### Lmdb
 *
 * [Lmdb](https://en.wikipedia.org/wiki/Lightning_Memory-Mapped_Database) is a widely used key/value dabase library with
 * C++ bindings. On Ubuntu, and Ubuntu-derived, Linux distributions, Lmdb installation is done with:
 * ```
 * sudo apt install liblmdb-dev
 * ```
 * m1 uses Lmdb to store ancillary data and strings. Its main storage space uses the same memory-mapped OS
 * feature as Lmdb, but not Lmdb itself.
 *
 * ### Boost
 *
 * [Boost](https://en.wikipedia.org/wiki/Boost_(C%2B%2B_libraries)) is a widely used general-purpose set of C++
 * libraries. On Ubuntu, and Ubuntu-derived, Linux distributions, Boost installation is done with:
 * ```
 * sudo apt install libboost-all-dev
 * ```
 *
 * ### Qt
 *
 * [Qt](https://en.wikipedia.org/wiki/Qt_(software)) is a widely used GUI library for C++. In fact it is more
 * than just a GUI toolkit and includes an entire development environment complete with several IDE interfaces
 * and even extensions to the C++ language itself (the so-called "[signals and slots](https://en.wikipedia.org/wiki/Signals_and_slots)").
 *
 * Qt has both a paid and an open-source version. The latter can be downloaded from [the company's website](https://www.qt.io/download-open-source).
 *
 * **CAUTION**: Qt's regional mirrors are not always reliable (especially in India), and one of the better ones, from the US or
 * Europe, should sometimes be manually chosen (as a CMD line option passed to the installer).
 * See [this page](https://download.qt.io/static/mirrorlist/mirmon/) or [this one](https://download.qt.io/static/mirrorlist/) for a list of Qt mirrors.
 * ## Source Download
 *
 * As usual with any GitHub repo:
 * ```
 * git clone https://github.com/Eridu-Coders/m1.git
 * ```
 *
 * ## m1 Compilation
 *
 * Load the project (the `CMakeLists.txt` file) into the _Qt Creator_ IDE and launch the compilation from there,
 * in Debug (many runtime messages) or Release mode (faster). In Release mode, the option `-DQT_NO_DEBUG_OUTPUT`
 * in `CMAKE_CXX_FLAGS` should be added to the options list in advanced mode ("Projects" tab of the IDE), to disable the runtime messages.
 *
 * \image html m1_Screenshot_02.png
 *
 * Also, make sure that the build directories are at the same level as `m1_src`, so that the executables can access the
 * icon `svg` files within that directory.
 *
 * Launch the application with the command (in the Debug or Release build directory):
 * ```
 * ./m1 -rpg
 * ```
 *
 * This will load the sample data from the _Baghad Gita_ and Plato's _Republic_. Afterwards, the application can be re-launched without
 * the load process (and therefore without erasing your data) with:
 * ```
 * ./m1
 * ```
 *
 * \image html ShankhaChakra.png
 */
