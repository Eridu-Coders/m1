
#include "m1A_constants.h"

namespace M1Env{

// [OWNS_] Special Vertex ID (Edge type) of ownership edges
extern M1Env::SpecialItemID OWNS_SIID;
// [BLNGS] Special Vertex ID (Edge type) of ownership edges (reciprocal of OWNS_ above))
extern M1Env::SpecialItemID BLNGS_SIID;
// [_ISA_] Special Vertex ID (Edge type) of type edges
extern M1Env::SpecialItemID ISA_SIID;
// [_ITO_] Special Vertex ID (Edge type) of type edges (reciprocal of _ISA_ above))
extern M1Env::SpecialItemID ITO_SIID;
// [WROTE] Special Vertex ID (Edge type) wrote / written by
extern M1Env::SpecialItemID TEXT_WROTE_SIID;
// [WRTBY] Special Vertex ID (Edge type) wrote / written by (reciprocal of WROTE above))
extern M1Env::SpecialItemID TEXT_WRITTEN_BY_SIID;
// [EQV_1] Special Vertex ID (Edge type) equivalence relation
extern M1Env::SpecialItemID EQUIVALENT_1_SIID;
// [EQV_2] Special Vertex ID (Edge type) equivalence relation (reciprocal of EQV_1 above))
extern M1Env::SpecialItemID EQUIVALENT_2_SIID;
// [DTSDN] Special Vertex ID (Edge type) DS from / to
extern M1Env::SpecialItemID DATA_SOURCE_FROM_SIID;
// [DTSUP] Special Vertex ID (Edge type) DS from / to (reciprocal of DTSDN above))
extern M1Env::SpecialItemID DATA_SOURCE_TO_SIID;
// [OCCLX] Special Vertex ID (Edge type) Lexicon Occurrences
extern M1Env::SpecialItemID LEXICON_OOCUR_DOWN_SIID;
// [OCCLY] Special Vertex ID (Edge type) Lexicon Occurrences (reciprocal of OCCLX above))
extern M1Env::SpecialItemID LEXICON_OOCUR_UP_SIID;
// [C2OBG] Special Vertex ID (Edge type) begin chunk + reciprocal
extern M1Env::SpecialItemID TW_CHUNK_2_OCC_BEGIN_SIID;
// [O2CBG] Special Vertex ID (Edge type) begin chunk + reciprocal (reciprocal of C2OBG above))
extern M1Env::SpecialItemID TW_OCC_2_CHUNK_BEGIN_SIID;
// [C2OEN] Special Vertex ID (Edge type) end chunk + reciprocal
extern M1Env::SpecialItemID TW_CHUNK_2_OCC_END_SIID;
// [O2CEN] Special Vertex ID (Edge type) end chunk + reciprocal (reciprocal of C2OEN above))
extern M1Env::SpecialItemID TW_OCC_2_CHUNK_END_SIID;
// [FOLDR] Special Vertex ID (Vertex type) of folders (ordinary vertices with no special role)
extern M1Env::SpecialItemID FOLDER_SIID;
// [WFORM] Special Vertex ID (Vertex type) of word form vertices
extern M1Env::SpecialItemID WFORM_SIID;
// [URLNK] Special Vertex ID (Vertex type) Url link
extern M1Env::SpecialItemID TEXT_URL_LINK_SIID;
// [AUTO_] Special Vertex ID (Edge type) of AUTO edges
extern M1Env::SpecialItemID AUTO_SIID;
// [OCCUR] Special Vertex ID (Edge type) of form occurrence edges
extern M1Env::SpecialItemID OCCUR_SIID;
// [OCCIN] Special Vertex ID (Edge type) of form to point of occurrence edges
extern M1Env::SpecialItemID OCCURS_IN_SIID;
// [SLKNM] sloka number field
extern M1Env::SpecialItemID TEXT_SLOKA_NUMBER_SIID;
// [CHPNM] chapter number field
extern M1Env::SpecialItemID TEXT_CHAP_NUMBER_SIID;
// [LFGRM] Lexicon form Grammatical analysis
extern M1Env::SpecialItemID TEXT_LEXICON_GRAMMAR_SIID;
// [TXVRT] text version type: (G)round/(T)ranaslation
extern M1Env::SpecialItemID TEXT_VER_TYPE_SIID;
// [TXATL] alternate text title
extern M1Env::SpecialItemID TEXT_ALT_TITLE_SIID;
// [TXSBT] text subtitle
extern M1Env::SpecialItemID TEXT_SUB_TITLE_SIID;
// [CAPTL] Occurrence field capitalization flag
extern M1Env::SpecialItemID CAPTL_SIID;
// [PCTLF] Occurrence field left punctuation
extern M1Env::SpecialItemID PCTLF_SIID;
// [PCTRT] Occurrence field right punctuation
extern M1Env::SpecialItemID PCTRT_SIID;
// [MKPLF] Occurrence field markup left
extern M1Env::SpecialItemID MKPLF_SIID;
// [MKPRT] Occurrence field markup right
extern M1Env::SpecialItemID MKPRT_SIID;
// [STPOS] Occurrence field sentence position
extern M1Env::SpecialItemID STPOS_SIID;
// [HLCLR] Color of text highlight category
extern M1Env::SpecialItemID HLCLR_SIID;
// [TRSLW] Gita transliteration field
extern M1Env::SpecialItemID TEXT_WORD_TRANSLIT_SIID;
// [DCTRF] Gita dictionary ref. field
extern M1Env::SpecialItemID TEXT_WORD_DICT_REF_SIID;
// [TRSLF] Gita transliteration field
extern M1Env::SpecialItemID TEXT_WFW_TRANSLIT_SIID;
// [WFTRN] WfW unit Translation field
extern M1Env::SpecialItemID TEXT_WFW_TRANSLAT_SIID;
// [WFPOS] WfW form POS tag
extern M1Env::SpecialItemID TEXT_WFW_POS_SIID;
// [WFGRM] WfW form Grammatical analysis
extern M1Env::SpecialItemID TEXT_WFW_GRM_SIID;
// [TXLNG] TEI @xml:lang text language field
extern M1Env::SpecialItemID TEXT_LANGUAGE_SIID;
// [TEXID] TEI @xml:id attribute irrespective of tag
extern M1Env::SpecialItemID TEI_XMLID_ATTR_SIID;
// [TETYP] TEI @type attribute
extern M1Env::SpecialItemID TEI_TYPE_ATTR_SIID;
// [TEINA] TEI @n attribute
extern M1Env::SpecialItemID TEI_N_ATTR_SIID;
// [TERND] TEI @rend attribute (for <hi>)
extern M1Env::SpecialItemID TEI_REND_ATTR_SIID;
// [TEPCL] TEI @place attribute (for <note>)
extern M1Env::SpecialItemID TEI_PLACE_ATTR_SIID;
// [TELNG] TEI @xml:lang attribute
extern M1Env::SpecialItemID TEI_LANG_ATTR_SIID;
// [TEWHN] TEI @when attribute (for <date>)
extern M1Env::SpecialItemID TEI_WHEN_ATTR_SIID;
// [TEUNT] TEI @unit attribute (for <citedRange>, <biblScope>)
extern M1Env::SpecialItemID TEI_UNIT_ATTR_SIID;
// [TETGT] TEI @target attribute (for <ref>)
extern M1Env::SpecialItemID TEI_TARGET_ATTR_SIID;
// [TEREF] TEI @ref attribute irrespective of tag
extern M1Env::SpecialItemID TEI_REF_ATTR_SIID;
// [TELVL] TEI @level attribute (for <title>)
extern M1Env::SpecialItemID TEI_LEVEL_ATTR_SIID;
// [NMTMK] TEI <name>/<author>/<term> key (@xml:id, or @ref without leading #)
extern M1Env::SpecialItemID TEI_NAME_TERM_KEY_SIID;
// [TETAG] TEI tag name (for mult-tag nodes like TXTCK)
extern M1Env::SpecialItemID TEI_TAG_NAME_SIID;
// [TETBR] TEI table row count
extern M1Env::SpecialItemID TEI_TABLE_ROWS_SIID;
// [TETBC] TEI table column count
extern M1Env::SpecialItemID TEI_TABLE_COLS_SIID;
// [TERRL] TEI table row role
extern M1Env::SpecialItemID TEI_ROW_ROLE_SIID;
// [TEGRP] TEI <graphic> path
extern M1Env::SpecialItemID TEI_GRAPHIC_SIID;
// [TELTP] TEI <list> type
extern M1Env::SpecialItemID TEI_LIST_TYPE_SIID;
// [PERFN] Person first name / praenomen
extern M1Env::SpecialItemID PERS_FIRST_NAME_SIID;
// [PERMN] Person middle name(s)
extern M1Env::SpecialItemID PERS_MIDDLE_NAME_SIID;
// [PERPN] Person patronymic
extern M1Env::SpecialItemID PERS_PATRONYMIC_SIID;
// [PERNN] Person nickname / cognomen
extern M1Env::SpecialItemID PERS_NICKNAME_SIID;
// [PERLN] Person last name / nomen
extern M1Env::SpecialItemID PERS_LAST_NAME_SIID;
// [PERHN] Person honorific (Sir, Dr., Saint, ...)
extern M1Env::SpecialItemID PERS_HONORIFIC_SIID;
// [PERTL] Person title (ecclesiastical, nobility, ...)
extern M1Env::SpecialItemID PERS_TITLE_SIID;
// [PERTB] Person toponymic byname (of Seville, da Vinci, ...)
extern M1Env::SpecialItemID PERS_TOPONYMIC_SIID;
// [PERBN] Person birth date (free text)
extern M1Env::SpecialItemID PERS_BIRTH_DATE_SIID;
// [PERDN] Person death date (free text)
extern M1Env::SpecialItemID PERS_DEATH_DATE_SIID;
// [PERRN] Person regnal / generational number (XIV, Jr., ...)
extern M1Env::SpecialItemID PERS_REGNAL_SIID;
// [PERGN] Person generational suffix (Jr., Sr., II, ...) displayed after the last name
extern M1Env::SpecialItemID PERS_GENERATIONAL_SIID;
// [PERAL] Person alias(es) / pseudonym(s)
extern M1Env::SpecialItemID PERS_ALIAS_SIID;
// [ORGRL] Organization role(s) (TEI <org> @role)
extern M1Env::SpecialItemID ORG_ROLE_SIID;
// [ORGDS] Organization description (TEI <org>/<desc>)
extern M1Env::SpecialItemID ORG_DESC_SIID;
// [ORGFD] Organization foundation date, free text (TEI <event type="founding">)
extern M1Env::SpecialItemID ORG_FOUNDED_SIID;
// [ORGDD] Organization dissolution date, free text (TEI <event type="dissolution">)
extern M1Env::SpecialItemID ORG_DISSOLVED_SIID;
// [ORGLC] Organization location (TEI <org>/<location>)
extern M1Env::SpecialItemID ORG_LOCATION_SIID;
// [ORGID] Organization identifier, "TYPE: value" or "value" (TEI <org>/<idno>)
extern M1Env::SpecialItemID ORG_IDNO_SIID;
// [ORGNT] Organization note (TEI <org>/<note>)
extern M1Env::SpecialItemID ORG_NOTE_SIID;
// [TEIID] GUID of a TEI <div>, <p>, <head>, <quote>, <figure>, <row> or <item> (its @xml:id without the leading _)
extern M1Env::SpecialItemID TEI_GUID_SIID;
// [MSGLK] Phone number messaging app links (W/T/S/V)
extern M1Env::SpecialItemID PHONE_MSG_LINKS_SIID;
// [PHNCC] Phone number country code
extern M1Env::SpecialItemID PHONE_COUNTRY_CODE_SIID;
// [AICPL] AI chat state: pre-launch (set-up, not started yet)
extern M1Env::SpecialItemID AICHAT_PRELAUNCH_SIID;
// [AICON] AI chat state: ongoing conversation
extern M1Env::SpecialItemID AICHAT_ONGOING_SIID;
// [AICCL] AI chat state: closed (cannot be reopened)
extern M1Env::SpecialItemID AICHAT_CLOSED_SIID;
// [AICMD] AI chat: model name (e.g. gemini-4-carbon)
extern M1Env::SpecialItemID AICHAT_MODEL_SIID;
// [AICSI] AI chat: system instructions
extern M1Env::SpecialItemID AICHAT_INSTRUCTIONS_SIID;
// [AICTL] AI chat: thinking level (minimal/low/medium/high)
extern M1Env::SpecialItemID AICHAT_THINKING_SIID;
// [AICEX] AI chat: ItemID of the chosen example cycle
extern M1Env::SpecialItemID AICHAT_EXAMPLE_SIID;
// [AICCN] AI chat: TEI context package frozen at Start Chat / Refresh Context
extern M1Env::SpecialItemID AICHAT_CONTEXT_SIID;
// [AICPT] AI chat: total prompt tokens
extern M1Env::SpecialItemID AICHAT_PROMPT_TOKENS_SIID;
// [AICKT] AI chat: total cached prompt tokens
extern M1Env::SpecialItemID AICHAT_CACHED_TOKENS_SIID;
// [AICOT] AI chat: total output (incl. thinking) tokens
extern M1Env::SpecialItemID AICHAT_OUTPUT_TOKENS_SIID;
// [AICCO] AI chat: total estimated cost (USD)
extern M1Env::SpecialItemID AICHAT_COST_SIID;
// [AICRR] AI chat: raw text of the last response
extern M1Env::SpecialItemID AICHAT_RAW_RESPONSE_SIID;
// [AICLX] AI chat: ItemIDs (space-separated) of the context elements whose lexicon entries are exported
extern M1Env::SpecialItemID AICHAT_LEXICON_ELEMENTS_SIID;
// [AICDF] AI chat: text of the prompt area not sent yet (emptied when the prompt is sent)
extern M1Env::SpecialItemID AICHAT_DRAFT_SIID;
// [FSPTH] File pointer (FSFIL): absolute path of the file in the file system
extern M1Env::SpecialItemID FILE_PATH_SIID;

// [ROOT_] Special Vertex ID of "Global graph root"
extern M1Env::SpecialItemID ROOT_SIID;
// [HOME_] Special Vertex ID of "Home"
extern M1Env::SpecialItemID HOME_SIID;
// [TYPE_] Special Vertex ID of "Root of all types"
extern M1Env::SpecialItemID TYPE_NODE_SIID;
// [TXWKK] Special Vertex ID of "Texts Work Area"
extern M1Env::SpecialItemID TEXT_WORK_SIID;
// [PERSN] Special Vertex ID of "Person (type)"
extern M1Env::SpecialItemID PERS_TYPE_SIID;
// [ORGN_] Special Vertex ID of "Organization (type)"
extern M1Env::SpecialItemID ORG_TYPE_SIID;
// [CTCID] Special Vertex ID of "Contact ID (type)"
extern M1Env::SpecialItemID CONTACT_ID_SIID;
// [EMLCI] Special Vertex ID of "E-mail ID (type)"
extern M1Env::SpecialItemID CTC_EMAIL_SIID;
// [PHNCI] Special Vertex ID of "Phone Number (type)"
extern M1Env::SpecialItemID CTC_PHONE_SIID;
// [DCDCI] Special Vertex ID of "Discord ID (type)"
extern M1Env::SpecialItemID CTC_DISCORD_SIID;
// [FBKCI] Special Vertex ID of "Facebook URL (type)"
extern M1Env::SpecialItemID CTC_FACEBOOK_SIID;
// [SCTCI] Special Vertex ID of "SnapChat URL (type)"
extern M1Env::SpecialItemID CTC_SNAPCHAT_SIID;
// [ISTCI] Special Vertex ID of "Instagram URL (type)"
extern M1Env::SpecialItemID CTC_INSTAGRAM_SIID;
// [WCTCI] Special Vertex ID of "WeChat URL (type)"
extern M1Env::SpecialItemID CTC_WECHAT_SIID;
// [LKNCI] Special Vertex ID of "LinkedIn URL (type)"
extern M1Env::SpecialItemID CTC_LINKEDIN_SIID;
// [TWTCI] Special Vertex ID of "X URL (type)"
extern M1Env::SpecialItemID CTC_X_SIID;
// [YTBCI] Special Vertex ID of "YouTube URL (type)"
extern M1Env::SpecialItemID CTC_YOUTUBE_SIID;
// [SCKCI] Special Vertex ID of "Substack URL (type)"
extern M1Env::SpecialItemID CTC_SUBSTACK_SIID;
// [RLFLD] Special Vertex ID of "Role folder"
extern M1Env::SpecialItemID ROLE_FLDR_SIID;
// [TEXT_] Special Vertex ID of "Texts Root (type)"
extern M1Env::SpecialItemID TEXT_SIID;
// [WORKS] Special Vertex ID of "Works Root (type)"
extern M1Env::SpecialItemID WORKS_SIID;
// [_MSG_] Special Vertex ID of "Inboxes / Message Root Type"
extern M1Env::SpecialItemID MSG_TYPE_SIID;
// [ME___] Special Vertex ID of "Me"
extern M1Env::SpecialItemID ME_SIID;
// [DSTBN] Special Vertex ID of "Dustbin"
extern M1Env::SpecialItemID DUSTBIN_SIID;
// [EMAIL] Special Vertex ID of "Email Inbox"
extern M1Env::SpecialItemID EMAIL_TYPE_SIID;
// [WHTSP] Special Vertex ID of "Whatsapp Inbox"
extern M1Env::SpecialItemID WHTSP_TYPE_SIID;
// [DSCRD] Special Vertex ID of "Discord Inbox"
extern M1Env::SpecialItemID DSCRD_TYPE_SIID;
// [GCHAT] Special Vertex ID of "GChat Inbox"
extern M1Env::SpecialItemID GCHAT_TYPE_SIID;
// [SMS__] Special Vertex ID of "SMS Inbox"
extern M1Env::SpecialItemID SMS_TYPE_SIID;
// [GRATT] Special Vertex ID of "Grammar Attributes (type)"
extern M1Env::SpecialItemID GRAMMAR_ATTR_SIID;
// [GRATV] Special Vertex ID of "Grammar Attr. Value (type)"
extern M1Env::SpecialItemID GRAMMAR_ATTR_VAL_SIID;
// [LEMMA] Special Vertex ID of "Lemma (type)"
extern M1Env::SpecialItemID LEMMA_SIID;
// [NLENT] Special Vertex ID of "NLP Entity (type)"
extern M1Env::SpecialItemID NLENT_SIID;
// [NLPOS] Special Vertex ID of "NLP Pos code (type)"
extern M1Env::SpecialItemID NLPOS_SIID;
// [NLTAG] Special Vertex ID of "NLP Tag code (type)"
extern M1Env::SpecialItemID NLTAG_SIID;
// [STPSC] Special Vertex ID of "Stephanus Section (type)"
extern M1Env::SpecialItemID STEPHANUS_SIID;
// [TXTVR] Special Vertex ID of "Text Version (type)"
extern M1Env::SpecialItemID TXTVR_SIID;
// [TXTNT] Special Vertex ID of "Notes (type)"
extern M1Env::SpecialItemID TXTNT_SIID;
// [TXDIV] Special Vertex ID of "Text Div (type)"
extern M1Env::SpecialItemID TEXT_DIV_SIID;
// [TXTPR] Special Vertex ID of "Text Paragraph (type)"
extern M1Env::SpecialItemID TEXT_PARA_SIID;
// [TXTCK] Special Vertex ID of "Text Chunk (type)"
extern M1Env::SpecialItemID TEXT_CHUNK_SIID;
// [TXTAB] Special Vertex ID of "Text Table (type)"
extern M1Env::SpecialItemID TEXT_TABLE_SIID;
// [TXTRW] Special Vertex ID of "Text Table Row (type)"
extern M1Env::SpecialItemID TEXT_ROW_SIID;
// [TXTCL] Special Vertex ID of "Text Table Cell (type)"
extern M1Env::SpecialItemID TEXT_CELL_SIID;
// [TXFIG] Special Vertex ID of "TEI <figure> (type)"
extern M1Env::SpecialItemID TEXT_FIGURE_SIID;
// [TXQTE] Special Vertex ID of "TEI <quote> (type)"
extern M1Env::SpecialItemID TEXT_QUOTE_SIID;
// [TEIEG] Special Vertex ID of "TEI <eg> (type)"
extern M1Env::SpecialItemID TEXT_EG_SIID;
// [TXLST] Special Vertex ID of "TEI <list> (type)"
extern M1Env::SpecialItemID TEXT_LIST_SIID;
// [TXITM] Special Vertex ID of "TEI <item> (type)"
extern M1Env::SpecialItemID TEXT_ITEM_SIID;
// [LEXEY] Special Vertex ID of "Lexicon Entry"
extern M1Env::SpecialItemID LEXICON_ENTRY_SIID;
// [LEXFL] Special Vertex ID of "Lexicon Folder"
extern M1Env::SpecialItemID LEXICON_FOLDR_SIID;
// [LXSNS] Special Vertex ID of "Lexicon Sense"
extern M1Env::SpecialItemID LEXICON_SENSE_SIID;
// [TXTST] Special Vertex ID of "TEI Subtitle"
extern M1Env::SpecialItemID SUBTITLE_SIID;
// [TXTBK] Special Vertex ID of "Book (type)"
extern M1Env::SpecialItemID TEXT_BOOK_SIID;
// [TXTCH] Special Vertex ID of "Chapter (type)"
extern M1Env::SpecialItemID TEXT_CHAPTER_SIID;
// [TXSNT] Special Vertex ID of "Sentence (type)"
extern M1Env::SpecialItemID TEXT_SENTENCE_SIID;
// [TXSLK] Special Vertex ID of "Sloka (type)"
extern M1Env::SpecialItemID SLOKA_SIID;
// [TXHLT] Special Vertex ID of "Highlight (type)"
extern M1Env::SpecialItemID TEXT_HIGHLIGHT_SIID;
// [TXHLC] Special Vertex ID of "Highlight category (type)"
extern M1Env::SpecialItemID TEXT_HIGHLIGHT_CAT_SIID;
// [TXHLF] Special Vertex ID of "Highlight Folder (type)"
extern M1Env::SpecialItemID TEXT_HIGHLIGHT_FLDR_SIID;
// [TXHCF] Special Vertex ID of "Highlight Categories Folder"
extern M1Env::SpecialItemID TEXT_HIGHLIGHT_CAT_FLDR_SIID;
// [TXHCK] Special Vertex ID of "Highlight Chunk"
extern M1Env::SpecialItemID TEXT_HIGHLIGHT_CHUNK_SIID;
// [SKFLD] Special Vertex ID of "Sloka folder"
extern M1Env::SpecialItemID TEXT_SLOKA_FLDR_SIID;
// [TXHQT] Special Vertex ID of "Highlight Quotation (type)"
extern M1Env::SpecialItemID TEXT_HIGHLIGHT_QUOTE_SIID;
// [SLKLN] Special Vertex ID of "Sloka Lines (type)"
extern M1Env::SpecialItemID TEXT_SLOKA_LINE_SIID;
// [INRIA] Special Vertex ID of "INRIA Dictionary Reference"
extern M1Env::SpecialItemID TEXT_WORD_DREF_INRIA_SIID;
// [SLTRN] Special Vertex ID of "Sloka Translation (type)"
extern M1Env::SpecialItemID TEXT_SLOKA_TRANSLATION_SIID;
// [SLTRL] Special Vertex ID of "Sloka Transliteration (type)"
extern M1Env::SpecialItemID TEXT_SLOKA_TRANSLIT_SIID;
// [SLBHS] Special Vertex ID of "Sloka Bhashya (type)"
extern M1Env::SpecialItemID TEXT_SLOKA_BHASHYA_SIID;
// [TRLUN] Special Vertex ID of "WfW Translation Unit (type)"
extern M1Env::SpecialItemID TEXT_WFW_UNIT_SIID;
// [WFFRM] Special Vertex ID of "WfW Form (type)"
extern M1Env::SpecialItemID TEXT_WFW_FORM_SIID;
// [AICHT] Special Vertex ID of "AI Chats Root (type)"
extern M1Env::SpecialItemID AICHAT_SIID;
// [AICFL] Special Vertex ID of "AI Chat Context Folder"
extern M1Env::SpecialItemID AICHAT_CONTEXT_FLDR_SIID;
// [CYCEX] Special Vertex ID of "Example Cycles (type)"
extern M1Env::SpecialItemID AICHAT_EXAMPLE_CYCLE_SIID;
// [AICHL] Special Vertex ID of "AI Chat Log (type)"
extern M1Env::SpecialItemID AICHAT_LOG_SIID;
// [FSFIL] Special Vertex ID of "File (type)"
extern M1Env::SpecialItemID FILE_SIID;
// [ABBR_] Special Vertex ID of "Abbreviation"
extern M1Env::SpecialItemID ABBR__SIID;
// [ANMCY] Special Vertex ID of "Animacy"
extern M1Env::SpecialItemID ANMCY_SIID;
// [ASPCT] Special Vertex ID of "Aspect"
extern M1Env::SpecialItemID ASPCT_SIID;
// [CASE_] Special Vertex ID of "Case"
extern M1Env::SpecialItemID CASE__SIID;
// [CTNJY] Special Vertex ID of "Conjunction type"
extern M1Env::SpecialItemID CTNJY_SIID;
// [CLSVT] Special Vertex ID of "Clusivity"
extern M1Env::SpecialItemID CLSVT_SIID;
// [DEFIN] Special Vertex ID of "Definiteness or state"
extern M1Env::SpecialItemID DEFIN_SIID;
// [DEGRE] Special Vertex ID of "Degree"
extern M1Env::SpecialItemID DEGRE_SIID;
// [DEIXI] Special Vertex ID of "Relative location encoded in demonstratives"
extern M1Env::SpecialItemID DEIXI_SIID;
// [DRXSF] Special Vertex ID of "Person to which deixis is relative"
extern M1Env::SpecialItemID DRXSF_SIID;
// [EVDNT] Special Vertex ID of "Evidentiality"
extern M1Env::SpecialItemID EVDNT_SIID;
// [EPXTS] Special Vertex ID of "External part of speech"
extern M1Env::SpecialItemID EPXTS_SIID;
// [FOREI] Special Vertex ID of "Is this a foreign word?"
extern M1Env::SpecialItemID FOREI_SIID;
// [GENDE] Special Vertex ID of "Gender"
extern M1Env::SpecialItemID GENDE_SIID;
// [MOOD_] Special Vertex ID of "Mood"
extern M1Env::SpecialItemID MOOD__SIID;
// [NCNLS] Special Vertex ID of "Noun class"
extern M1Env::SpecialItemID NCNLS_SIID;
// [NTMYP] Special Vertex ID of "Numeral type"
extern M1Env::SpecialItemID NTMYP_SIID;
// [NUMBE] Special Vertex ID of "Number"
extern M1Env::SpecialItemID NUMBE_SIID;
// [PERSO] Special Vertex ID of "Person"
extern M1Env::SpecialItemID PERSO_SIID;
// [PLRTY] Special Vertex ID of "Polarity"
extern M1Env::SpecialItemID PLRTY_SIID;
// [POLIT] Special Vertex ID of "Politeness"
extern M1Env::SpecialItemID POLIT_SIID;
// [POSS_] Special Vertex ID of "Possessive"
extern M1Env::SpecialItemID POSS__SIID;
// [PTRNY] Special Vertex ID of "Pronominal type"
extern M1Env::SpecialItemID PTRNY_SIID;
// [REFLE] Special Vertex ID of "Reflexive"
extern M1Env::SpecialItemID REFLE_SIID;
// [II___] Special Vertex ID of "In initio"
extern M1Env::SpecialItemID II____SIID;
// [TENSE] Special Vertex ID of "Tense"
extern M1Env::SpecialItemID TENSE_SIID;
// [TYPO_] Special Vertex ID of "Is this a misspelled word?"
extern M1Env::SpecialItemID TYPO__SIID;
// [VFRBR] Special Vertex ID of "Form of verb or deverbative"
extern M1Env::SpecialItemID VFRBR_SIID;
// [VCRBN] Special Vertex ID of "Verb conjugation"
extern M1Env::SpecialItemID VCRBN_SIID;
// [VTRBY] Special Vertex ID of "Verb type"
extern M1Env::SpecialItemID VTRBY_SIID;
// [UNDCD] Special Vertex ID of "Undecided codes"
extern M1Env::SpecialItemID UNDCD_SIID;
// [VOICE] Special Vertex ID of "Voice"
extern M1Env::SpecialItemID VOICE_SIID;
// [NPIIC] Special Vertex ID of "IIC-in intio compositi"
extern M1Env::SpecialItemID NPIIC_SIID;
// [NPIIV] Special Vertex ID of "IIV-in intio verbi"
extern M1Env::SpecialItemID NPIIV_SIID;
// [NPADJ] Special Vertex ID of "ADJ-adjective"
extern M1Env::SpecialItemID NPADJ_SIID;
// [NPADP] Special Vertex ID of "ADP-adposition"
extern M1Env::SpecialItemID NPADP_SIID;
// [NPADV] Special Vertex ID of "ADV-adverb"
extern M1Env::SpecialItemID NPADV_SIID;
// [NPAUX] Special Vertex ID of "AUX-auxiliary"
extern M1Env::SpecialItemID NPAUX_SIID;
// [NPCNJ] Special Vertex ID of "CCONJ-coordinating conjunction"
extern M1Env::SpecialItemID NPCNJ_SIID;
// [NPDET] Special Vertex ID of "DET-determiner"
extern M1Env::SpecialItemID NPDET_SIID;
// [NPIND] Special Vertex ID of "IND-indeclinable"
extern M1Env::SpecialItemID NPIND_SIID;
// [NPINT] Special Vertex ID of "INTJ-interjection"
extern M1Env::SpecialItemID NPINT_SIID;
// [NPNON] Special Vertex ID of "NOUN-noun"
extern M1Env::SpecialItemID NPNON_SIID;
// [NPNUM] Special Vertex ID of "NUM-numeral"
extern M1Env::SpecialItemID NPNUM_SIID;
// [NPPRT] Special Vertex ID of "PART-particle"
extern M1Env::SpecialItemID NPPRT_SIID;
// [NPPRN] Special Vertex ID of "PRON-pronoun"
extern M1Env::SpecialItemID NPPRN_SIID;
// [NPPPN] Special Vertex ID of "PROPN-proper noun"
extern M1Env::SpecialItemID NPPPN_SIID;
// [NPPCT] Special Vertex ID of "PUNCT-punctuation"
extern M1Env::SpecialItemID NPPCT_SIID;
// [NPSCJ] Special Vertex ID of "SCONJ-subordinating conjunction"
extern M1Env::SpecialItemID NPSCJ_SIID;
// [NPSYM] Special Vertex ID of "SYM-symbol"
extern M1Env::SpecialItemID NPSYM_SIID;
// [NPVRB] Special Vertex ID of "VERB-verb"
extern M1Env::SpecialItemID NPVRB_SIID;
// [NPXXX] Special Vertex ID of "X-other"
extern M1Env::SpecialItemID NPXXX_SIID;
// [NTGSE] Special Vertex ID of ".-punctuation mark, sentence closer"
extern M1Env::SpecialItemID NTGSE_SIID;
// [NTGCM] Special Vertex ID of ",-punctuation mark, comma"
extern M1Env::SpecialItemID NTGCM_SIID;
// [NTLRB] Special Vertex ID of "-LRB--left round bracket"
extern M1Env::SpecialItemID NTLRB_SIID;
// [NTRRB] Special Vertex ID of "-RRB--right round bracket"
extern M1Env::SpecialItemID NTRRB_SIID;
// [NTOQM] Special Vertex ID of "``-opening quotation mark"
extern M1Env::SpecialItemID NTOQM_SIID;
// [NTCQM] Special Vertex ID of """-closing quotation mark"
extern M1Env::SpecialItemID NTCQM_SIID;
// [NTCRM] Special Vertex ID of "''-closing quotation mark"
extern M1Env::SpecialItemID NTCRM_SIID;
// [NTGCL] Special Vertex ID of ":-punctuation mark, colon or ellipsis"
extern M1Env::SpecialItemID NTGCL_SIID;
// [NTDOL] Special Vertex ID of "$-symbol, currency"
extern M1Env::SpecialItemID NTDOL_SIID;
// [NTSRP] Special Vertex ID of "#-symbol, number sign"
extern M1Env::SpecialItemID NTSRP_SIID;
// [NTAFX] Special Vertex ID of "AFX-affix"
extern M1Env::SpecialItemID NTAFX_SIID;
// [NTGCC] Special Vertex ID of "CC-conjunction, coordinatinf"
extern M1Env::SpecialItemID NTGCC_SIID;
// [NTGCD] Special Vertex ID of "CD-cardinal number"
extern M1Env::SpecialItemID NTGCD_SIID;
// [NTGDT] Special Vertex ID of "DT-determiner"
extern M1Env::SpecialItemID NTGDT_SIID;
// [NTGEX] Special Vertex ID of "EX-existential there"
extern M1Env::SpecialItemID NTGEX_SIID;
// [NTGFW] Special Vertex ID of "FW-foreign word"
extern M1Env::SpecialItemID NTGFW_SIID;
// [NTHYP] Special Vertex ID of "HYPH-punctuation mark, hyphen"
extern M1Env::SpecialItemID NTHYP_SIID;
// [NTGIN] Special Vertex ID of "IN-conjunction, subordinating or preposition"
extern M1Env::SpecialItemID NTGIN_SIID;
// [NTGJJ] Special Vertex ID of "JJ-adjective (English), other noun-modifier (Chinese)"
extern M1Env::SpecialItemID NTGJJ_SIID;
// [NTJJR] Special Vertex ID of "JJR-adjective, comparative"
extern M1Env::SpecialItemID NTJJR_SIID;
// [NTJJS] Special Vertex ID of "JJS-adjective, superlative"
extern M1Env::SpecialItemID NTJJS_SIID;
// [NTGLS] Special Vertex ID of "LS-list item marker"
extern M1Env::SpecialItemID NTGLS_SIID;
// [NTGMD] Special Vertex ID of "MD-verb, modal auxiliary"
extern M1Env::SpecialItemID NTGMD_SIID;
// [NTNIL] Special Vertex ID of "NIL-missing taf"
extern M1Env::SpecialItemID NTNIL_SIID;
// [NTGNN] Special Vertex ID of "NN-noun, singular or mass"
extern M1Env::SpecialItemID NTGNN_SIID;
// [NTNNP] Special Vertex ID of "NNP-noun, proper singular"
extern M1Env::SpecialItemID NTNNP_SIID;
// [NTNPP] Special Vertex ID of "NNPS-noun, proper plural"
extern M1Env::SpecialItemID NTNPP_SIID;
// [NTNNS] Special Vertex ID of "NNS-noun, plural"
extern M1Env::SpecialItemID NTNNS_SIID;
// [NTPDT] Special Vertex ID of "PDT-predeterminer"
extern M1Env::SpecialItemID NTPDT_SIID;
// [NTPOS] Special Vertex ID of "POS-possessive endinf"
extern M1Env::SpecialItemID NTPOS_SIID;
// [NTPRP] Special Vertex ID of "PRP-pronoun, personal"
extern M1Env::SpecialItemID NTPRP_SIID;
// [NTPR$] Special Vertex ID of "PRP$-pronoun, possessive"
extern M1Env::SpecialItemID NTPR$_SIID;
// [NTGRB] Special Vertex ID of "RB-adverb"
extern M1Env::SpecialItemID NTGRB_SIID;
// [NTRBR] Special Vertex ID of "RBR-adverb, comparative"
extern M1Env::SpecialItemID NTRBR_SIID;
// [NTRBS] Special Vertex ID of "RBS-adverb, superlative"
extern M1Env::SpecialItemID NTRBS_SIID;
// [NTGRP] Special Vertex ID of "RP-adverb, particle"
extern M1Env::SpecialItemID NTGRP_SIID;
// [NTGTO] Special Vertex ID of "TO-infinitival “to”"
extern M1Env::SpecialItemID NTGTO_SIID;
// [NTGUH] Special Vertex ID of "UH-interjection"
extern M1Env::SpecialItemID NTGUH_SIID;
// [NTGVB] Special Vertex ID of "VB-verb, base form"
extern M1Env::SpecialItemID NTGVB_SIID;
// [NTVBD] Special Vertex ID of "VBD-verb, past tense"
extern M1Env::SpecialItemID NTVBD_SIID;
// [NTVBG] Special Vertex ID of "VBG-verb, gerund or present participle"
extern M1Env::SpecialItemID NTVBG_SIID;
// [NTVBN] Special Vertex ID of "VBN-verb, past participle"
extern M1Env::SpecialItemID NTVBN_SIID;
// [NTVBP] Special Vertex ID of "VBP-verb, non-3rd person singular present"
extern M1Env::SpecialItemID NTVBP_SIID;
// [NTVBZ] Special Vertex ID of "VBZ-verb, 3rd person singular present"
extern M1Env::SpecialItemID NTVBZ_SIID;
// [NTWDT] Special Vertex ID of "WDT-wh-determiner"
extern M1Env::SpecialItemID NTWDT_SIID;
// [NTGWP] Special Vertex ID of "WP-wh-pronoun, personal"
extern M1Env::SpecialItemID NTGWP_SIID;
// [NTWP$] Special Vertex ID of "WP$-wh-pronoun, possessive"
extern M1Env::SpecialItemID NTWP$_SIID;
// [NTWRB] Special Vertex ID of "WRB-wh-adverb"
extern M1Env::SpecialItemID NTWRB_SIID;
// [NTGSP] Special Vertex ID of "SP-space (English), sentence-final particle (Chinese)"
extern M1Env::SpecialItemID NTGSP_SIID;
// [NTADD] Special Vertex ID of "ADD-email"
extern M1Env::SpecialItemID NTADD_SIID;
// [NTNFP] Special Vertex ID of "NFP-superfluous punctuation"
extern M1Env::SpecialItemID NTNFP_SIID;
// [NTGGW] Special Vertex ID of "GW-additional word in multi-word expression"
extern M1Env::SpecialItemID NTGGW_SIID;
// [NTGXX] Special Vertex ID of "XX-unknown"
extern M1Env::SpecialItemID NTGXX_SIID;
// [NTBES] Special Vertex ID of "BES-auxiliary “be”"
extern M1Env::SpecialItemID NTBES_SIID;
// [NTHVS] Special Vertex ID of "HVS-forms of “have”"
extern M1Env::SpecialItemID NTHVS_SIID;
// [NT_SP] Special Vertex ID of "_SP-whitespace"
extern M1Env::SpecialItemID NT_SP_SIID;


    /// latest graph version (highest version number in g_special_vertices / g_vertices of gen_graph_init.py)
    const unsigned int GRAPH_LATEST_VERSION = 4;

    class GraphInit{
        public:
            static void set_pseudo_constants();
            static void dbg_dump_pseudo_constants();
            static void init_base();
            static void v_01_to_02();
            static void v_02_to_03();
            static void v_03_to_04();
            static void upgrade_step(unsigned int p_from_version);
            static int refresh_icon_paths();
            static void data_migration_step(unsigned int p_to_version);
            static QList<M1Env::SpecialItemID> cm_gram_attr_list; 
    };
    
} // end namespace M1Env
