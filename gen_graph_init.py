#!/usr/bin/python3
# -*- coding: utf-8 -*-

__author__ = 'fi11222'

import re
import json
import sys

# downloaded from https://universaldependencies.org/u/feat/index.html and formated with dnl_morph_attr.py
g_attr_values = [
    ('Abbr', 'abbreviation', [
        ('Yes', 'ABYES', 'it is abbreviation'),
    ]),
    ('Animacy', 'animacy', [
        ('Anim', 'ANANM', 'animate'),
        ('Hum', 'ANHUM', 'human'),
        ('Inan', 'ANINN', 'inanimate'),
        ('Nhum', 'ANNHM', 'non-human'),
    ]),
    ('Aspect', 'aspect', [
        ('Hab', 'ASHAB', 'habitual aspect'),
        ('Imp', 'ASIMP', 'imperfect aspect'),
        ('Iter', 'ASITR', 'iterative / frequentative aspect'),
        ('Perf', 'ASPRF', 'perfect aspect'),
        ('Prog', 'ASPRG', 'progressive aspect'),
        ('Prosp', 'ASPRS', 'prospective aspect'),
    ]),
    ('Case', 'case', [
        ('Abs', 'CSABS', 'absolutive'),
        ('Acc', 'CSACC', 'accusative / oblique'),
        ('Erf', 'CSERG', 'ergative'),
        ('Nom', 'CSNOM', 'nominative / direct'),
        ('Abe', 'CSABE', 'abessive / caritive / privative'),
        ('Ben', 'CSBEN', 'benefactive / destinative'),
        ('Cau', 'CSCAU', 'causative / motivative / purposive'),
        ('Cmp', 'CSCMP', 'comparative'),
        ('Cns', 'CSCNS', 'considerative'),
        ('Com', 'CSCOM', 'comitative / associative'),
        ('Dat', 'CSDAT', 'dative'),
        ('Dis', 'CSDIS', 'distributive'),
        ('Equ', 'CSEQU', 'equative'),
        ('Gen', 'CSGEN', 'genitive'),
        ('Ins', 'CSINS', 'instrumental / instructive'),
        ('Par', 'CSPAR', 'partitive'),
        ('Tem', 'CSTEM', 'temporal'),
        ('Tra', 'CSTRA', 'translative / factive'),
        ('Voc', 'CSVOC', 'vocative'),
        ('Abl', 'CSABL', 'ablative / adelative'),
        ('Add', 'CSADD', 'additive'),
        ('Ade', 'CSADE', 'adessive'),
        ('All', 'CSALL', 'allative / adlative'),
        ('Del', 'CSDEL', 'delative / superelative'),
        ('Ela', 'CSELA', 'elative / inelative'),
        ('Ess', 'CSESS', 'essive / prolative'),
        ('Ill', 'CSILL', 'illative / inlative'),
        ('Ine', 'CSINE', 'inessive'),
        ('Lat', 'CSLAT', 'lative / directional allative'),
        ('Loc', 'CSLOC', 'locative'),
        ('Per', 'CSPER', 'perlative'),
        ('Sbe', 'CSSBE', 'subelative'),
        ('Sbl', 'CSSBL', 'sublative'),
        ('Spl', 'CSSPL', 'superlative'),
        ('Sub', 'CSSUB', 'subessive'),
        ('Sup', 'CSSUP', 'superessive'),
        ('Ter', 'CSTER', 'terminative / terminal allative'),
    ]),
    ('ConjType', 'conjunction type', [
        ('Cmp', 'CTCMP', 'comparing conjunction'),
        ('Oper', 'CTOPR', 'mathematical operator'),
        ('Pred', 'CTPRD', 'subordinating conjunction introducing a secondary predicate'),
    ]),
    ('Clusivity', 'clusivity', [
        ('Ex', 'CLSEX', 'exclusive'),
        ('In', 'CLSIN', 'inclusive'),
    ]),
    ('Definite', 'definiteness or state', [
        ('Com', 'DFCOM', 'complex'),
        ('Cons', 'DFCNS', 'construct state / reduced definiteness'),
        ('Def', 'DFDEF', 'definite'),
        ('Ind', 'DFIND', 'indefinite'),
        ('Spec', 'DFSPC', 'specific indefinite'),
    ]),
    ('Degree', 'degree', [
        ('Abs', 'DGABS', 'absolute superlative'),
        ('Auf', 'DGAUG', 'augmentative'),
        ('Cmp', 'DGCMP', 'comparative, second degree'),
        ('Dim', 'DGDIM', 'diminutive'),
        ('Equ', 'DGEQU', 'equative'),
        ('Pos', 'DGPOS', 'positive, first degree'),
        ('Sup', 'DGSUP', 'superlative, third degree'),
    ]),
    ('Deixis', 'relative location encoded in demonstratives', [
        ('Abv', 'DXABV', 'above the reference point'),
        ('Bel', 'DXBEL', 'below the reference point'),
        ('Even', 'DXEVN', 'at the same level as the reference point'),
        ('Med', 'DXMED', 'medial'),
        ('Nvis', 'DXNVS', 'not visible'),
        ('Prox', 'DXPRX', 'proximate'),
        ('Remt', 'DXRMT', 'remote, distal'),
    ]),
    ('DeixisRef', 'person to which deixis is relative', [
        ('1', 'DRXS1', 'deixis relative to the first person participant (speaker)'),
        ('2', 'DRXS2', 'deixis relative to the second person participant (hearer)'),
    ]),
    ('Evident', 'evidentiality', [
        ('Fh', 'EVDFH', 'firsthand'),
        ('Nfh', 'EVNFH', 'non-firsthand'),
    ]),
    ('ExtPos', 'external part of speech', [
        ('ADJ', 'EPADJ', 'adjective-like expression'),
        ('ADP', 'EPADP', 'adposition-like expression'),
        ('ADV', 'EPADV', 'adverb-like expression'),
        ('AUX', 'EPAUX', 'auxiliary-like expression'),
        ('CCONJ', 'CCONJ', 'coordinating conjunction-like expression'),
        ('DET', 'EPDET', 'determiner-like expression'),
        ('INTJ', 'EINTJ', 'interjection-like expression'),
        ('PRON', 'EPRON', 'pronoun-like expression'),
        ('PROPN', 'PROPN', 'proper noun-like expression'),
        ('SCONJ', 'SCONJ', 'subordinator-like expression'),
    ]),
    ('Foreign', 'is this a foreign word?', [
        ('Yes', 'FRYES', 'it is foreign'),
    ]),
    ('Gender', 'gender', [
        ('Com', 'GNCOM', 'common gender'),
        ('Fem', 'GNFEM', 'feminine gender'),
        ('Masc', 'GMASC', 'masculine gender'),
        ('Neut', 'GNEUT', 'neuter gender'),
    ]),
    ('Mood', 'mood', [
        ('Ben', 'MDBEN', 'benedictive / precative'),
        ('Adm', 'MDADM', 'admirative'),
        ('Cnd', 'MDCND', 'conditional'),
        ('Des', 'MDDES', 'desiderative'),
        ('Imp', 'MDIMP', 'imperative'),
        ('Its', 'MDITS', 'intensive'),
        ('Ind', 'MDIND', 'indicative or realis'),
        ('Int', 'MDINT', 'interrogative'),
        ('Irr', 'MDIRR', 'irrealis'),
        ('Jus', 'MDJUS', 'jussive / injunctive'),
        ('Nec', 'MDNEC', 'necessitative'),
        ('Opt', 'MDOPT', 'optative'),
        ('Pot', 'MDPOT', 'potential'),
        ('Prp', 'MDPRP', 'purposive'),
        ('Qot', 'MDQOT', 'quotative'),
        ('Sub', 'MDSUB', 'subjunctive / conjunctive'),
    ]),
    ('NounClass', 'noun class', [
        ('Bantu1', 'NCBN1', 'singular, persons'),
        ('Bantu2', 'NCBN2', 'plural, persons'),
        ('Bantu3', 'NCBN3', 'singular, plants, thin objects'),
        ('Bantu4', 'NCBN4', 'plural, plants, thin objects'),
        ('Bantu5', 'NCBN5', 'singular, fruits, round objects, paired things'),
        ('Bantu6', 'NCBN6', 'plural, fruits, round objects, paired things'),
        ('Bantu7', 'NCBN7', 'singular, things, diminutives'),
        ('Bantu8', 'NCBN8', 'plural, things, diminutives'),
        ('Bantu9', 'NCBN9', 'singular, animals, things'),
        ('Bantu10', 'NCB10', 'plural, animals, things'),
        ('Bantu11', 'NCB11', 'long thin objects, natural phenomena, abstracts'),
        ('Bantu12', 'NCB12', 'singular, small things, diminutives'),
        ('Bantu13', 'NCB13', 'plural or mass, small amount of mass'),
        ('Bantu14', 'NCB14', 'plural, diminutives'),
        ('Bantu15', 'NCB15', 'verbal nouns, infinitives'),
        ('Bantu16', 'NCB16', 'definite location, close to somethinf'),
        ('Bantu17', 'NCB17', 'indefinite location, direction, movement'),
        ('Bantu18', 'NCB18', 'definite location, inside somethinf'),
        ('Bantu19', 'NCB19', 'little bit of, pejorative plural'),
        ('Bantu20', 'NCB20', 'singular, augmentatives'),
        ('Bantu21', 'NCB21', 'singular, augmentatives, derogatives'),
        ('Bantu22', 'NCB22', 'plural, augmentatives'),
        ('Bantu23', 'NCB23', 'location with place names'),
        ('Wol1', 'NCWL1', 'Wolof noun class 1/l_verse_k (singular human)'),
        ('Wol2', 'NCWL2', 'Wolof noun class 2/ñ (plural human)'),
        ('Wol3', 'NCWL3', 'Wolof noun class 3/g (singular)'),
        ('Wol4', 'NCWL4', 'Wolof noun class 4/j (singular)'),
        ('Wol5', 'NCWL5', 'Wolof noun class 5/b (singular)'),
        ('Wol6', 'NCWL6', 'Wolof noun class 6/m (singular)'),
        ('Wol7', 'NCWL7', 'Wolof noun class 7/l (singular)'),
        ('Wol8', 'NCWL8', 'Wolof noun class 8/y (plural non-human)'),
        ('Wol9', 'NCWL9', 'Wolof noun class 9/s (singular)'),
        ('Wol10', 'NCW10', 'Wolof noun class 10/w (singular)'),
        ('Wol11', 'NCW11', 'Wolof noun class 11/g (location)'),
        ('Wol12', 'NCW12', 'Wolof noun class 12/n (manner)'),
    ]),
    ('NumType', 'numeral type', [
        (
        'Card', 'NTCRD', 'cardinal number or corresponding interrogative / relative / indefinite / demonstrative word'),
        ('Dist', 'NTDST', 'distributive numeral'),
        ('Frac', 'NTFRC', 'fraction'),
        ('Mult', 'NTMLT',
         'multiplicative numeral or corresponding interrogative / relative / indefinite / demonstrative word'),
        ('Ord', 'NTORD', 'ordinal number or corresponding interrogative / relative / indefinite / demonstrative word'),
        ('Range', 'NTRNG', 'range of values'),
        ('Sets', 'NTSTS', 'number of sets of things; collective numeral'),
    ]),
    ('Number', 'number', [
        ('Coll', 'NMCLL', 'collective / mass / singulare tantum'),
        ('Count', 'NMCNT', 'count plural'),
        ('Dual', 'NDUAL', 'dual number'),
        ('Grpa', 'NMGRP', 'greater paucal number'),
        ('Grpl', 'NMGRL', 'greater plural number'),
        ('Inv', 'NMINV', 'inverse number'),
        ('Pauc', 'NMBPC', 'paucal number'),
        ('Plur', 'NPLUR', 'plural number'),
        ('Ptan', 'NMPTN', 'plurale tantum'),
        ('Sing', 'NSING', 'singular number'),
        ('Tri', 'NMTRI', 'trial number'),
    ]),
    ('Person', 'person', [
        ('0', 'PRSN0', 'zero person'),
        ('1', 'PRSN1', 'first person'),
        ('2', 'PRSN2', 'second person'),
        ('3', 'PRSN3', 'third person'),
        ('4', 'PRSN4', 'fourth person'),
    ]),
    ('Polarity', 'polarity', [
        ('Neg', 'PLNEG', 'negative'),
        ('Pos', 'PLPOS', 'positive, affirmative'),
    ]),
    ('Polite', 'politeness', [
        ('Elev', 'PLELV', 'referent elevatinf'),
        ('Form', 'PLFRM', 'formal register'),
        ('Humb', 'PLHMB', 'speaker humblinf'),
        ('Infm', 'PLINF', 'informal register'),
    ]),
    ('Poss', 'possessive', [
        ('Yes', 'PSYES', 'it is possessive'),
    ]),
    ('PronType', 'pronominal type', [
        ('Art', 'PTART', 'article'),
        ('Dem', 'PTDEM', 'demonstrative pronoun, determiner, numeral or adverb'),
        ('Emp', 'PTEMP', 'emphatic determiner'),
        ('Exc', 'PTEXC', 'exclamative determiner'),
        ('Ind', 'PTIND', 'indefinite pronoun, determiner, numeral or adverb'),
        ('Int', 'PTINT', 'interrogative pronoun, determiner, numeral or adverb'),
        ('Neg', 'PTNEG', 'negative pronoun, determiner or adverb'),
        ('Prs', 'PTPRS', 'personal or possessive personal pronoun or determiner'),
        ('Rcp', 'PTRCP', 'reciprocal pronoun'),
        ('Rel', 'PTREL', 'relative pronoun, determiner, numeral or adverb'),
        ('Tot', 'PTTOT', 'total (collective) pronoun, determiner or adverb'),
    ]),
    ('Reflex', 'reflexive', [
        ('Yes', 'RFYES', 'it is reflexive'),
    ]),
    ('II', 'In Initio', [
        ('iic', 'IICOM', 'in initio compositi'),
        ('iiv', 'IIVRB', 'in initio verbi'),
    ]),
    ('Tense', 'tense', [
        ('Fut', 'TNFUT', 'future tense'),
        ('Imp', 'TNIMP', 'imperfect'),
        ('Past', 'TNPST', 'past tense / preterite / aorist'),
        ('Pqp', 'TNPQP', 'pluperfect'),
        ('Pres', 'TNPRS', 'present / non-past tense / aorist'),
    ]),
    ('Typo', 'is this a misspelled word?', [
        ('Yes', 'TYYES', 'it is typo'),
    ]),
    ('VerbForm', 'form of verb or deverbative', [
        ('Conv', 'VFCNV', 'converb, transgressive, adverbial participle, verbal adverb'),
        ('Fin', 'VFFIN', 'finite verb'),
        ('Gdv', 'VFGDV', 'gerundive'),
        ('Ger', 'VFGER', 'gerund'),
        ('Inf', 'VFINF', 'infinitive'),
        ('Part', 'VFPRT', 'participle, verbal adjective'),
        ('Sup', 'VFSUP', 'supine'),
        ('Cau', 'VFCAU', 'causative'),
        ('Vnoun', 'VFVNN', 'verbal noun, masdar'),
    ]),
    ('VerbConj', 'verb conjugation', [
        ('[1]', 'VBCJ1', 'first conjugation'),
        ('[2]', 'VBCJ2', 'second conjugation'),
        ('[3]', 'VBCJ3', 'third conjugation'),
        ('[4]', 'VBCJ4', '4th conjugation'),
        ('[5]', 'VBCJ5', '5th conjugation'),
        ('[6]', 'VBCJ6', '6th conjugation'),
        ('[7]', 'VBCJ7', '7th conjugation'),
        ('[8]', 'VBCJ8', '8th conjugation'),
        ('[9]', 'VBCJ9', '9th conjugation'),
        ('[10]', 'VCJ10', '10th conjugation'),
    ]),
    ('VerbType', 'verb type', [
        ('Aux', 'VTAUX', 'auxiliary verb'),
        ('Cop', 'VTCOP', 'copula verb'),
        ('Mod', 'VTMOD', 'modal verb'),
        ('Light', 'VTLGH', 'light (support) verb'),
        ('Quasi', 'VTRQS', 'quasi-verb'),
    ]),
    ('Undecided', 'undecided codes', [
        ('act', '__ACT', ''),
        ('agt', '__AGT', ''),
        ('per', '__PER', ''),
        ('tasil', '__TSL', ''),
    ]),
    ('Voice', 'voice', [
        ('Act', 'VCACT', 'active or actor-focus voice'),
        ('Antip', 'VCANT', 'antipassive voice'),
        ('Bfoc', 'VCBFC', 'beneficiary-focus voice'),
        ('Cau', 'VCCAU', 'causative voice'),
        ('Dir', 'VCDIR', 'direct voice'),
        ('Inv', 'VCINV', 'inverse voice'),
        ('Lfoc', 'VCLFC', 'location-focus voice'),
        ('Mid', 'VCMID', 'middle voice'),
        ('Pass', 'VCPSS', 'passive or patient-focus voice'),
        ('Rcp', 'VCRCP', 'reciprocal voice'),
    ])
]

g_nlp_pos_list = [
    ('NPIIC', 'IIC', 'in intio compositi'),
    ('NPIIV', 'IIV', 'in intio verbi'),
    ('NPADJ', 'ADJ', 'adjective'),
    ('NPADP', 'ADP', 'adposition'),
    ('NPADV', 'ADV', 'adverb'),
    ('NPAUX', 'AUX', 'auxiliary'),
    ('NPCNJ', 'CCONJ', 'coordinating conjunction'),
    ('NPDET', 'DET', 'determiner'),
    ('NPIND', 'IND', 'indeclinable'),
    ('NPINT', 'INTJ', 'interjection'),
    ('NPNON', 'NOUN', 'noun'),
    ('NPNUM', 'NUM', 'numeral'),
    ('NPPRT', 'PART', 'particle'),
    ('NPPRN', 'PRON', 'pronoun'),
    ('NPPPN', 'PROPN', 'proper noun'),
    ('NPPCT', 'PUNCT', 'punctuation'),
    ('NPSCJ', 'SCONJ', 'subordinating conjunction'),
    ('NPSYM', 'SYM', 'symbol'),
    ('NPVRB', 'VERB', 'verb'),
    ('NPXXX', 'X', 'other')
]

g_nlp_tag_list = [
    ('NTGSE', '.', 'punctuation mark, sentence closer'),
    ('NTGCM', ',', 'punctuation mark, comma'),
    ('NTLRB', '-LRB-', 'left round bracket'),
    ('NTRRB', '-RRB-', 'right round bracket'),
    ('NTOQM', '``', 'opening quotation mark'),
    ('NTCQM', '""', 'closing quotation mark'),
    ("NTCRM", "''", 'closing quotation mark'),
    ('NTGCL', ':', 'punctuation mark, colon or ellipsis'),
    ('NTDOL', '$', 'symbol, currency'),
    ('NTSRP', '#', 'symbol, number sign'),
    ('NTAFX', 'AFX', 'affix'),
    ('NTGCC', 'CC', 'conjunction, coordinatinf'),
    ('NTGCD', 'CD', 'cardinal number'),
    ('NTGDT', 'DT', 'determiner'),
    ('NTGEX', 'EX', 'existential there'),
    ('NTGFW', 'FW', 'foreign word'),
    ('NTHYP', 'HYPH', 'punctuation mark, hyphen'),
    ('NTGIN', 'IN', 'conjunction, subordinating or preposition'),
    ('NTGJJ', 'JJ', 'adjective (English), other noun-modifier (Chinese)'),
    ('NTJJR', 'JJR', 'adjective, comparative'),
    ('NTJJS', 'JJS', 'adjective, superlative'),
    ('NTGLS', 'LS', 'list item marker'),
    ('NTGMD', 'MD', 'verb, modal auxiliary'),
    ('NTNIL', 'NIL', 'missing taf'),
    ('NTGNN', 'NN', 'noun, singular or mass'),
    ('NTNNP', 'NNP', 'noun, proper singular'),
    ('NTNPP', 'NNPS', 'noun, proper plural'),
    ('NTNNS', 'NNS', 'noun, plural'),
    ('NTPDT', 'PDT', 'predeterminer'),
    ('NTPOS', 'POS', 'possessive endinf'),
    ('NTPRP', 'PRP', 'pronoun, personal'),
    ('NTPR$', 'PRP$', 'pronoun, possessive'),
    ('NTGRB', 'RB', 'adverb'),
    ('NTRBR', 'RBR', 'adverb, comparative'),
    ('NTRBS', 'RBS', 'adverb, superlative'),
    ('NTGRP', 'RP', 'adverb, particle'),
    ('NTGTO', 'TO', 'infinitival “to”'),
    ('NTGUH', 'UH', 'interjection'),
    ('NTGVB', 'VB', 'verb, base form'),
    ('NTVBD', 'VBD', 'verb, past tense'),
    ('NTVBG', 'VBG', 'verb, gerund or present participle'),
    ('NTVBN', 'VBN', 'verb, past participle'),
    ('NTVBP', 'VBP', 'verb, non-3rd person singular present'),
    ('NTVBZ', 'VBZ', 'verb, 3rd person singular present'),
    ('NTWDT', 'WDT', 'wh-determiner'),
    ('NTGWP', 'WP', 'wh-pronoun, personal'),
    ('NTWP$', 'WP$', 'wh-pronoun, possessive'),
    ('NTWRB', 'WRB', 'wh-adverb'),
    ('NTGSP', 'SP', 'space (English), sentence-final particle (Chinese)'),
    ('NTADD', 'ADD', 'email'),
    ('NTNFP', 'NFP', 'superfluous punctuation'),
    ('NTGGW', 'GW', 'additional word in multi-word expression'),
    ('NTGXX', 'XX', 'unknown'),
    ('NTBES', 'BES', 'auxiliary “be”'),
    ('NTHVS', 'HVS', 'forms of “have”'),
    ('NT_SP', '_SP', 'whitespace')
]

g_special_vertices = [
    # [l_version, l_mnemo, l_label, l_flags, l_icon_path, l_pseudo_constant,
    #  (reciprocal: l_mnemo_r, l_label_r, l_flags_r, l_icon_path_r, l_pseudo_constant_r) or None, l_comment]
    # l_label --> M1Store::SpecialItem::m_label (max SPECIAL_ITEM_LABEL_LEN - 1 = 38 UTF-8 bytes)
    # Edge type pairs
    # --------------------------- OWNS / BLNGS ---------------------------
    [1, 'OWNS_', 'Owns',                      ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SELECTABLE'],                        'OWNS_ICON_PATH',             'OWNS_SIID',
       ('BLNGS', 'Belongs to',                ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_INSERT_AT_TOP', 'SI_IS_SELECTABLE'],    'BLNGS_ICON_PATH',            'BLNGS_SIID'),                     'Special Vertex ID (Edge type) of ownership edges'],
    # --------------------------- ISA / ITO ---------------------------
    [1, '_ISA_', 'Is a',                      ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SPECIAL_EDGE', 'SI_IS_SELECTABLE'],  'ISA_ICON_PATH',              'ISA_SIID',
       ('_ITO_', 'Type of',                   ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SELECTABLE'],                        'ITO_ICON_PATH',              'ITO_SIID'),                       'Special Vertex ID (Edge type) of type edges'],
    # --------------------------- WROTE / WRTBY ---------------------------
    [1, 'WROTE', 'Wrote',                     ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SELECTABLE'],                        'TEXT_WROTE_ICON_PATH',      'TEXT_WROTE_SIID',
       ('WRTBY', 'Written by',                ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SELECTABLE'],                        'TEXT_WRITTEN_BY_ICON_PATH', 'TEXT_WRITTEN_BY_SIID'),            'Special Vertex ID (Edge type) wrote / written by'],
    # --------------------------- EQV_1 / EQV_2 ---------------------------
    [1, 'EQV_1', 'Equivalent (1)',            ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SELECTABLE'],                        'EQUIVALENT_ICON_PATH',      'EQUIVALENT_1_SIID',
       ('EQV_2', 'Equivalent (2)',            ['SI_IS_TYPE', 'SI_EDGE_TYPE',
                                               'SI_IS_SELECTABLE'],                        'EQUIVALENT_ICON_PATH',      'EQUIVALENT_2_SIID'),               'Special Vertex ID (Edge type) equivalence relation'],
    # --------------------------- DS from / to ----------------------------
    [1, 'DTSDN', 'Data source from',          ['SI_IS_TYPE', 'SI_EDGE_TYPE'],              'DATA_SOURCE_ICON_PATH',     'DATA_SOURCE_FROM_SIID',
       ('DTSUP', 'Data source to',            ['SI_IS_TYPE', 'SI_EDGE_TYPE'],              'DATA_SOURCE_ICON_PATH',     'DATA_SOURCE_TO_SIID'),             'Special Vertex ID (Edge type) DS from / to'],
    # --------------------------- DS from / to ----------------------------
    [1, 'OCCLX', 'Lex entry to Occurrence',   ['SI_IS_TYPE', 'SI_EDGE_TYPE'],              'LEXICON_OOCUR_ICON_PATH',   'LEXICON_OOCUR_DOWN_SIID',
       ('OCCLY', 'Occurrence to Lex entry',   ['SI_IS_TYPE', 'SI_EDGE_TYPE'],              'LEXICON_OOCUR_ICON_PATH',   'LEXICON_OOCUR_UP_SIID'),           'Special Vertex ID (Edge type) Lexicon Occurrences'],
    # --------------------------- HS2OB / OC2HB ---------------------------
    [1, 'C2OBG', 'Chunk to occurrence begin', 'SI_IS_TYPE',                               'TW_SECTION_2_OCC_BEGIN_ICON_PATH', 'TW_CHUNK_2_OCC_BEGIN_SIID',
       ('O2CBG', 'Occurrence to chunk begin', 'SI_IS_TYPE',                               'TW_SECTION_2_OCC_BEGIN_ICON_PATH', 'TW_OCC_2_CHUNK_BEGIN_SIID'), 'Special Vertex ID (Edge type) begin chunk + reciprocal'],
    # --------------------------- HS2OE / OC2HE ---------------------------
    [1, 'C2OEN', 'Chunk to occurrence end',   'SI_IS_TYPE',                               'TW_SECTION_2_OCC_END_ICON_PATH',   'TW_CHUNK_2_OCC_END_SIID',
       ('O2CEN', 'Occurrence to chunk end',   'SI_IS_TYPE',                               'TW_SECTION_2_OCC_END_ICON_PATH',   'TW_OCC_2_CHUNK_END_SIID'),   'Special Vertex ID (Edge type) end chunk + reciprocal'],
    # ---------------------------------------------------------------------
    # Edge-less vertex types
    [1, 'FOLDR', 'Folder',                    ['SI_IS_TYPE', 'SI_IS_SELECTABLE'],          'FOLDER_ICON_PATH',          'FOLDER_SIID', None,                'Special Vertex ID (Vertex type) of folders (ordinary vertices with no special role)'],
    [1, 'WFORM', 'Word form',                 ['SI_IS_TYPE', 'SI_IS_ICON_TYPE'],           'WFORM_ICON_PATH',           'WFORM_SIID', None,                 'Special Vertex ID (Vertex type) of word form vertices'],
    [1, 'URLNK', 'URL link',                  'SI_IS_TYPE',                                'TEXT_URL_LINK_ICON_PATH',   'TEXT_URL_LINK_SIID', None,         'Special Vertex ID (Vertex type) Url link'],
    # Edge types
    [1, 'AUTO_', 'Auto edge',                 ['SI_IS_TYPE', 'SI_EDGE_TYPE'],              'AUTO_ICON_PATH',            'AUTO_SIID', None,                 'Special Vertex ID (Edge type) of AUTO edges'],
    [1, 'OCCUR', 'Occurrence',                ['SI_IS_TYPE', 'SI_EDGE_TYPE'],              'OCCURRENCE_ICON_PATH',      'OCCUR_SIID', None,                 'Special Vertex ID (Edge type) of form occurrence edges'],
    [1, 'OCCIN', 'Occurs in',                 ['SI_IS_TYPE', 'SI_EDGE_TYPE',],             'OCCURRENCE_ICON_PATH',      'OCCURS_IN_SIID', None,             'Special Vertex ID (Edge type) of form to point of occurrence edges'],
    # Fields
    [1, 'SLKNM', 'Sloka number',              ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_SLOKA_NUMBER_SIID', None,     'sloka number field'],
    [1, 'CHPNM', 'Chapter number',            ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_CHAP_NUMBER_SIID', None,      'chapter number field'],
    [1, 'LFGRM', 'Lexicon form grammar',      ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_LEXICON_GRAMMAR_SIID', None,  'Lexicon form Grammatical analysis'],
    [1, 'TXVRT', 'Text version type',         ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_VER_TYPE_SIID', None,         'text version type: (G)round/(T)ranaslation'],
    [1, 'TXATL', 'Alternate title',           ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_ALT_TITLE_SIID', None,        'alternate text title'],
    [1, 'TXSBT', 'Subtitle',                  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_SUB_TITLE_SIID', None,        'text subtitle'],
    [1, 'CAPTL', 'Capitalization',            ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'CAPTL_SIID', None,                 'Occurrence field capitalization flag'],
    [1, 'PCTLF', 'Left punctuation',          ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PCTLF_SIID', None,                 'Occurrence field left punctuation'],
    [1, 'PCTRT', 'Right punctuation',         ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PCTRT_SIID', None,                 'Occurrence field right punctuation'],
    [1, 'MKPLF', 'Left markup',               ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'MKPLF_SIID', None,                 'Occurrence field markup left'],
    [1, 'MKPRT', 'Right markup',              ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'MKPRT_SIID', None,                 'Occurrence field markup right'],
    [1, 'STPOS', 'Sentence position',         ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'STPOS_SIID', None,                 'Occurrence field sentence position'],
    [1, 'HLCLR', 'Highlight color',           ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'HLCLR_SIID', None,                 'Color of text highlight category'],
    [1, 'TRSLW', 'Word transliteration',      ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_WORD_TRANSLIT_SIID', None,    'Gita transliteration field'],
    [1, 'DCTRF', 'Dictionary reference',      ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_WORD_DICT_REF_SIID', None,    'Gita dictionary ref. field'],
    [1, 'TRSLF', 'WfW transliteration',       ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_WFW_TRANSLIT_SIID', None,     'Gita transliteration field'],
    [1, 'WFTRN', 'WfW translation',           ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_WFW_TRANSLAT_SIID', None,     'WfW unit Translation field'],
    [1, 'WFPOS', 'WfW POS tag',               ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_WFW_POS_SIID', None,          'WfW form POS tag'],
    [1, 'WFGRM', 'WfW grammatical analysis',  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_WFW_GRM_SIID', None,          'WfW form Grammatical analysis'],
    [1, 'TXLNG', 'Text language',             ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEXT_LANGUAGE_SIID', None,         'TEI @xml:lang text language field'],
    [1, 'TEXID', 'TEI @xml:id',               ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_XMLID_ATTR_SIID', None,        'TEI @xml:id attribute irrespective of tag'],
    [1, 'TETYP', 'TEI @type',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_TYPE_ATTR_SIID', None,         'TEI @type attribute'],
    [1, 'TEINA', 'TEI @n',                    ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_N_ATTR_SIID', None,            'TEI @n attribute'],
    [1, 'TERND', 'TEI @rend',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_REND_ATTR_SIID', None,         'TEI @rend attribute (for <hi>)'],
    [1, 'TEPCL', 'TEI @place',                ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_PLACE_ATTR_SIID', None,        'TEI @place attribute (for <note>)'],
    [1, 'TELNG', 'TEI @xml:lang',             ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_LANG_ATTR_SIID', None,         'TEI @xml:lang attribute'],
    [1, 'TEWHN', 'TEI @when',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_WHEN_ATTR_SIID', None,         'TEI @when attribute (for <date>)'],
    [1, 'TEUNT', 'TEI @unit',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_UNIT_ATTR_SIID', None,         'TEI @unit attribute (for <citedRange>, <biblScope>)'],
    [1, 'TETGT', 'TEI @target',               ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_TARGET_ATTR_SIID', None,       'TEI @target attribute (for <ref>)'],
    [1, 'TEREF', 'TEI @ref',                  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_REF_ATTR_SIID', None,          'TEI @ref attribute irrespective of tag'],
    [1, 'TELVL', 'TEI @level',                ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_LEVEL_ATTR_SIID', None,        'TEI @level attribute (for <title>)'],
    [1, 'NMTMK', 'TEI name/term key',         ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_NAME_TERM_KEY_SIID', None,     'TEI <name>/<author>/<term> key (@xml:id, or @ref without leading #)'],
    [1, 'TETAG', 'TEI tag name',              ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_TAG_NAME_SIID', None,          'TEI tag name (for mult-tag nodes like TXTCK)'],
    [1, 'TETBR', 'TEI table row count',       ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_TABLE_ROWS_SIID', None,        'TEI table row count'],
    [1, 'TETBC', 'TEI table column count',    ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_TABLE_COLS_SIID', None,        'TEI table column count'],
    [1, 'TERRL', 'TEI table row role',        ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_ROW_ROLE_SIID', None,          'TEI table row role'],
    [1, 'TEGRP', 'TEI graphic path',          ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_GRAPHIC_SIID', None,           'TEI <graphic> path'],
    [1, 'TELTP', 'TEI list type',             ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_LIST_TYPE_SIID', None,         'TEI <list> type'],
    # --------------------------- Person name fields ----------------------
    [1, 'PERFN', 'First name',                ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_FIRST_NAME_SIID', None,       'Person first name / praenomen'],
    [1, 'PERMN', 'Middle name(s)',            ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_MIDDLE_NAME_SIID', None,      'Person middle name(s)'],
    [1, 'PERPN', 'Patronymic',                ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_PATRONYMIC_SIID', None,       'Person patronymic'],
    [1, 'PERNN', 'Nickname',                  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_NICKNAME_SIID', None,         'Person nickname / cognomen'],
    [1, 'PERLN', 'Last name',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_LAST_NAME_SIID', None,        'Person last name / nomen'],
    [1, 'PERHN', 'Honorific',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_HONORIFIC_SIID', None,        'Person honorific (Sir, Dr., Saint, ...)'],
    [1, 'PERTL', 'Title',                     ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_TITLE_SIID', None,            'Person title (ecclesiastical, nobility, ...)'],
    [1, 'PERTB', 'Toponymic byname',          ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_TOPONYMIC_SIID', None,        'Person toponymic byname (of Seville, da Vinci, ...)'],
    [1, 'PERBN', 'Birth date',                ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_BIRTH_DATE_SIID', None,       'Person birth date (free text)'],
    [1, 'PERDN', 'Death date',                ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_DEATH_DATE_SIID', None,       'Person death date (free text)'],
    [1, 'PERRN', 'Regnal number',             ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_REGNAL_SIID', None,           'Person regnal / generational number (XIV, Jr., ...)'],
    [1, 'PERGN', 'Generational suffix',       ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_GENERATIONAL_SIID', None,     'Person generational suffix (Jr., Sr., II, ...) displayed after the last name'],
    [1, 'PERAL', 'Alias(es)',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PERS_ALIAS_SIID', None,            'Person alias(es) / pseudonym(s)'],
    # --------------------------- Organization fields (ORGN_) -------------
    # name = node label; type, key and language: TETYP, NMTMK and TELNG
    [3, 'ORGRL', 'Organization role',        ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_ROLE_SIID',             None,  'Organization role(s) (TEI <org> @role)'],
    [3, 'ORGDS', 'Organization description', ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_DESC_SIID',             None,  'Organization description (TEI <org>/<desc>)'],
    [3, 'ORGFD', 'Foundation date',          ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_FOUNDED_SIID',          None,  'Organization foundation date, free text (TEI <event type="founding">)'],
    [3, 'ORGDD', 'Dissolution date',         ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_DISSOLVED_SIID',        None,  'Organization dissolution date, free text (TEI <event type="dissolution">)'],
    [3, 'ORGLC', 'Organization location',    ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_LOCATION_SIID',         None,  'Organization location (TEI <org>/<location>)'],
    [3, 'ORGID', 'Organization identifier',  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_IDNO_SIID',             None,  'Organization identifier, "TYPE: value" or "value" (TEI <org>/<idno>)'],
    [3, 'ORGNT', 'Organization note',        ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'ORG_NOTE_SIID',             None,  'Organization note (TEI <org>/<note>)'],
    [4, 'TEIID', 'TEI GUID',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'TEI_GUID_SIID',             None,  'GUID of a TEI <div>, <p>, <head>, <quote>, <figure>, <row> or <item> (its @xml:id without the leading _)'],
    # --------------------------- Contact ID fields -----------------------
    [1, 'MSGLK', 'Messaging app links',       ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PHONE_MSG_LINKS_SIID', None,       'Phone number messaging app links (W/T/S/V)'],
    [1, 'PHNCC', 'Phone country code',        ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'PHONE_COUNTRY_CODE_SIID', None,    'Phone number country code'],
    # --------------------------- AI chats (AICHT) -------------------------
    # life cycle states: edge-less icon types (one slot of m_type, swapped at each transition)
    [1, 'AICPL', 'AI chat: pre-launch',       ['SI_IS_TYPE', 'SI_IS_ICON_TYPE'],           'AICHAT_PRELAUNCH_ICON_PATH', 'AICHAT_PRELAUNCH_SIID', None,    'AI chat state: pre-launch (set-up, not started yet)'],
    [1, 'AICON', 'AI chat: ongoing',          ['SI_IS_TYPE', 'SI_IS_ICON_TYPE'],           'AICHAT_ONGOING_ICON_PATH',  'AICHAT_ONGOING_SIID', None,        'AI chat state: ongoing conversation'],
    [1, 'AICCL', 'AI chat: closed',           ['SI_IS_TYPE', 'SI_IS_ICON_TYPE'],           'AICHAT_CLOSED_ICON_PATH',   'AICHAT_CLOSED_SIID', None,         'AI chat state: closed (cannot be reopened)'],
    # fields of AICHT nodes
    [1, 'AICMD', 'AI chat model',             ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_MODEL_SIID', None,          'AI chat: model name (e.g. gemini-4-carbon)'],
    [1, 'AICSI', 'AI chat system instructions', ['SI_IS_TYPE', 'SI_FIELD_TYPE'],           None,                        'AICHAT_INSTRUCTIONS_SIID', None,   'AI chat: system instructions'],
    [1, 'AICTL', 'AI chat thinking level',    ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_THINKING_SIID', None,       'AI chat: thinking level (minimal/low/medium/high)'],
    [1, 'AICEX', 'AI chat example cycle',     ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_EXAMPLE_SIID', None,        'AI chat: ItemID of the chosen example cycle'],
    [1, 'AICCN', 'AI chat context snapshot',  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_CONTEXT_SIID', None,        'AI chat: TEI context package frozen at Start Chat / Refresh Context'],
    [1, 'AICPT', 'AI chat prompt tokens',     ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_PROMPT_TOKENS_SIID', None,  'AI chat: total prompt tokens'],
    [1, 'AICKT', 'AI chat cached tokens',     ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_CACHED_TOKENS_SIID', None,  'AI chat: total cached prompt tokens'],
    [1, 'AICOT', 'AI chat output tokens',     ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_OUTPUT_TOKENS_SIID', None,  'AI chat: total output (incl. thinking) tokens'],
    [1, 'AICCO', 'AI chat cost',              ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_COST_SIID', None,           'AI chat: total estimated cost (USD)'],
    [1, 'AICRR', 'AI chat raw response',      ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_RAW_RESPONSE_SIID', None,   'AI chat: raw text of the last response'],
    [1, 'AICLX', 'AI chat lexicon elements',  ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_LEXICON_ELEMENTS_SIID', None, 'AI chat: ItemIDs (space-separated) of the context elements whose lexicon entries are exported'],
    [2, 'AICDF', 'AI chat prompt draft',      ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'AICHAT_DRAFT_SIID', None,          'AI chat: text of the prompt area not sent yet (emptied when the prompt is sent)'],
    # file pointers (FSFIL vertices): absolute path of the file
    [1, 'FSPTH', 'File path',                 ['SI_IS_TYPE', 'SI_FIELD_TYPE'],             None,                        'FILE_PATH_SIID', None,             'File pointer (FSFIL): absolute path of the file in the file system'],
]

g_vertices = [
#    .123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789.123456789
#    |---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|---------|
# l_version,
    #   l_label,                        l_vertex_flag_list,              l_type_list,l_edges                l_mnemo, l_si_flag_list,                      l_icon_path,              l_pseudo_constant
    [1, 'Global graph root',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['FOLDR'],  None,                  'ROOT_', '0',                                 None,                     'ROOT_SIID'],
    [1, 'Home',                         ['FULL_VERTEX',  'IS_SPECIAL'],  ['FOLDR'],  [('BLNGS',  'ROOT_')], 'HOME_', '0',                                 None,                     'HOME_SIID'],
    [1, 'Root of all types',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'ROOT_')], 'TYPE_', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'TYPE_NODE_ICON_PATH',    'TYPE_NODE_SIID'],
    [1, 'Texts Work Area',              ['FULL_VERTEX',  'IS_SPECIAL'],  ['FOLDR'],  [('BLNGS',  'HOME_')], 'TXWKK', '0',                                 None,                     'TEXT_WORK_SIID'],
    [1, 'Person (type)',                ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'PERSN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'PERSON_ICON_PATH',       'PERS_TYPE_SIID'],
    [1, 'Organization (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'ORGN_', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'ORGANIZATION_ICON_PATH', 'ORG_TYPE_SIID'],
    [1, 'Contact ID (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'CTCID', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_ICON_TYPE'],                 'TYPE_NODE_ICON_PATH',    'CONTACT_ID_SIID'],
    [1, 'E-mail ID (type)',             ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'EMLCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_EMAIL_SIID'],
    [1, 'Phone Number (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'PHNCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_PHONE_SIID'],
    [1, 'Discord ID (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'DCDCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_DISCORD_SIID'],
    [1, 'Facebook URL (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'FBKCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_FACEBOOK_SIID'],
    [1, 'SnapChat URL (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'SCTCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_SNAPCHAT_SIID'],
    [1, 'Instagram URL (type)',         ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'ISTCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_INSTAGRAM_SIID'],
    [1, 'WeChat URL (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'WCTCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_WECHAT_SIID'],
    [1, 'LinkedIn URL (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'LKNCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_LINKEDIN_SIID'],
    [1, 'X URL (type)',                 ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'TWTCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_X_SIID'],
    [1, 'YouTube URL (type)',           ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'YTBCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_YOUTUBE_SIID'],
    [1, 'Substack URL (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_', 'CTCID'], None,          'SCKCI', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CONTACT_ID_ICON_PATH',   'CTC_SUBSTACK_SIID'],
    [1, 'Role folder',                  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'RLFLD', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'ROLE_FOLDER_ICON_PATH',  'ROLE_FLDR_SIID'],
    [1, 'Texts Root (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'HOME_')], 'TEXT_', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_ICON_PATH',         'TEXT_SIID'],
    [1, 'Works Root (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'HOME_')], 'WORKS', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'WORKS_ICON_PATH',        'WORKS_SIID'],
    #[1, 'Baghavad Gita',                ['FULL_VERTEX',  'IS_SPECIAL'],  ['FOLDR'],  [('BLNGS',  'HOME_')], 'BGRT_', '0',                                 None,                     'BG_ROOT_SIID'],
    #[1, 'The Republic (Plato)',         ['FULL_VERTEX',  'IS_SPECIAL'],  ['FOLDR'],  [('BLNGS',  'HOME_')], 'REPRT', '0',                                 None,                     'REPUBLIC_ROOT_SIID'],
    [1, 'Inboxes / Message Root Type',  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'HOME_')], '_MSG_', ['SI_IS_TYPE'],                      None,                     'MSG_TYPE_SIID'],
    [1, 'Me',                           ['FULL_VERTEX',  'IS_SPECIAL'],  ['PERSN'],  [('BLNGS',  'HOME_')], 'ME___', '0',                                 None,                     'ME_SIID'],
    [1, 'Dustbin',                      ['FULL_VERTEX',  'IS_SPECIAL'],  ['FOLDR'],  [('BLNGS',  'HOME_')], 'DSTBN', '0',                                 None,                     'DUSTBIN_SIID'],
    [1, 'Email Inbox',                  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  '_MSG_')], 'EMAIL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'EMAIL_TYPE_SIID'],
    [1, 'Whatsapp Inbox',               ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  '_MSG_')], 'WHTSP', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'WHTSP_TYPE_SIID'],
    [1, 'Discord Inbox',                ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  '_MSG_')], 'DSCRD', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'DSCRD_TYPE_SIID'],
    [1, 'GChat Inbox',                  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  '_MSG_')], 'GCHAT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'GCHAT_TYPE_SIID'],
    [1, 'SMS Inbox',                    ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  '_MSG_')], 'SMS__', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'SMS_TYPE_SIID'],
    [1, 'Grammar Attributes (type)',    ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'GRATT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'FOLDER_ICON_PATH',       'GRAMMAR_ATTR_SIID'],
    [1, 'Grammar Attr. Value (type)',   ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'GRATV', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'FOLDER_ICON_PATH',       'GRAMMAR_ATTR_VAL_SIID'],
    [1, 'Lemma (type)',                 ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'LEMMA', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_ICON_TYPE'],                 'LEMMA_ICON_PATH',        'LEMMA_SIID'],
    [1, 'NLP Entity (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'NLENT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'ENTITY_ICON_PATH',       'NLENT_SIID'],
    [1, 'NLP Pos code (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'NLPOS', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'POS_ICON_PATH',          'NLPOS_SIID'],
    [1, 'NLP Tag code (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'NLTAG', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'TAG_ICON_PATH',          'NLTAG_SIID'],
    [1, 'Stephanus Section (type)',     ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'STPSC', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'FOLDER_ICON_PATH',       'STEPHANUS_SIID'],
    [1, 'Text Version (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXTVR', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'FOLDER_ICON_PATH',       'TXTVR_SIID'],
    [1, 'Notes (type)',                 ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXTNT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'FOLDER_ICON_PATH',       'TXTNT_SIID'],
    [1, 'Text Div (type)',              ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXDIV', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_DIV_ICON_PATH',     'TEXT_DIV_SIID'],
    [1, 'Text Paragraph (type)',        ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXTPR', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_PARA_ICON_PATH',    'TEXT_PARA_SIID'],
    [1, 'Text Chunk (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXTCK', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_CHUNK_ICON_PATH',   'TEXT_CHUNK_SIID'],
    [1, 'Text Table (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXTAB', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_TABLE_ICON_PATH',   'TEXT_TABLE_SIID'],
    [1, 'Text Table Row (type)',        ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXTRW', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_ROW_ICON_PATH',     'TEXT_ROW_SIID'],
    [1, 'Text Table Cell (type)',       ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXTCL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_CELL_ICON_PATH',    'TEXT_CELL_SIID'],
    [1, 'TEI <figure> (type)',          ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXFIG', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_FIGURE_ICON_PATH',  'TEXT_FIGURE_SIID'],
    [1, 'TEI <quote> (type)',           ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXQTE', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'HL_QUOTE_ICON_PATH',     'TEXT_QUOTE_SIID'],
    [1, 'TEI <eg> (type)',              ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TEIEG', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'HL_QUOTE_ICON_PATH',     'TEXT_EG_SIID'],
    [1, 'TEI <list> (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXLST', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_LIST_ICON_PATH',    'TEXT_LIST_SIID'],
    [1, 'TEI <item> (type)',            ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXITM', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'TEXT_ITEM_ICON_PATH',    'TEXT_ITEM_SIID'],
    [1, 'Lexicon Entry',                ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'LEXEY', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'LEXICON_ENTRY_ICON_PATH','LEXICON_ENTRY_SIID'],
    [1, 'Lexicon Folder',               ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'LEXFL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'LEXICON_FOLDR_ICON_PATH','LEXICON_FOLDR_SIID'],
    [1, 'Lexicon Sense',                ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'LXSNS', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'LEXICON_SENSE_ICON_PATH','LEXICON_SENSE_SIID'],
    [1, 'TEI Subtitle',                 ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXTST', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'SUBTITLE_ICON_PATH',     'SUBTITLE_SIID'],
    [1, 'Book (type)',                  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXTBK', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'BOOK_ICON_PATH',         'TEXT_BOOK_SIID'],
    [1, 'Chapter (type)',               ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXTCH', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'CHAPTER_ICON_PATH',      'TEXT_CHAPTER_SIID'],
    [1, 'Sentence (type)',              ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXSNT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'SENTENCE_ICON_PATH',     'TEXT_SENTENCE_SIID'],
    [1, 'Sloka (type)',                 ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXSLK', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'SLOKA_ICON_PATH',        'SLOKA_SIID'],
    [1, 'Highlight (type)',             ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXHLT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'HIGHLIGHTER_ICON_PATH',  'TEXT_HIGHLIGHT_SIID'],
    [1, 'Highlight category (type)',    ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TXHLC', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'TEXT_HIGHLIGHT_CAT_SIID'],
    [1, 'Highlight Folder (type)',      ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXHLF', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'TEXT_HIGHLIGHT_FLDR_SIID'],
    [1, 'Highlight Categories Folder',  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXHCF', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  None,                     'TEXT_HIGHLIGHT_CAT_FLDR_SIID'],
    [1, 'Highlight Chunk',              ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXHCK', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  "HL_CHUNK_ICON_PATH",     'TEXT_HIGHLIGHT_CHUNK_SIID'],
    [1, 'Sloka folder',                 ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'SKFLD', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  "SLOKA_FOLDER_ICON_PATH", 'TEXT_SLOKA_FLDR_SIID'],
    [1, 'Highlight Quotation (type)',   ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'TXHQT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_EDGE_TYPE'],                   "HL_QUOTE_ICON_PATH",    'TEXT_HIGHLIGHT_QUOTE_SIID'],
    [1, 'Sloka Lines (type)',           ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'SLKLN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'TEXT_SLOKA_LINE_ICON_PATH', 'TEXT_SLOKA_LINE_SIID'],
    [1, 'INRIA Dictionary Reference',   ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'INRIA', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'FOLDER_ICON_PATH', 'TEXT_WORD_DREF_INRIA_SIID'],
    [1, 'Sloka Translation (type)',     ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'SLTRN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'TEXT_SLOKA_TRANSLATION_ICON_PATH', 'TEXT_SLOKA_TRANSLATION_SIID'],
    [1, 'Sloka Transliteration (type)', ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'SLTRL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'TEXT_SLOKA_TRANSLIT_ICON_PATH', 'TEXT_SLOKA_TRANSLIT_SIID'],
    [1, 'Sloka Bhashya (type)',         ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'SLBHS', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'TEXT_SLOKA_BHASHYA_ICON_PATH', 'TEXT_SLOKA_BHASHYA_SIID'],
    [1, 'WfW Translation Unit (type)',  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'TRLUN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'TEXT_WFW_UNIT_ICON_PATH', 'TEXT_WFW_UNIT_SIID'],
    [1, 'WfW Form (type)',              ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'TXWKK')], 'WFFRM', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'TEXT_WFW_FORM_ICON_PATH', 'TEXT_WFW_FORM_SIID'],
    # --------------------------- AI chats ---------------------------------
    [1, 'AI Chats Root (type)',         ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'HOME_')], 'AICHT', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'AICHAT_ICON_PATH',       'AICHAT_SIID'],
    [1, 'AI Chat Context Folder',       ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  None,                  'AICFL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_SELECTABLE'],                'AICHAT_CONTEXT_ICON_PATH', 'AICHAT_CONTEXT_FLDR_SIID'],
    [1, 'Example Cycles (type)',        ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'AICHT')], 'CYCEX', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE',
                                                                                                                      'SI_IS_ICON_TYPE'],                 'AICHAT_EXAMPLE_ICON_PATH', 'AICHAT_EXAMPLE_CYCLE_SIID'],
    # chat logs: TEXT_ + AICHL (ChatLogInterp, an ordinary text otherwise)
    [1, 'AI Chat Log (type)',           ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'AICHT')], 'AICHL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'TEXT_ICON_PATH',         'AICHAT_LOG_SIID'],
    # file pointers: label = file name, path in the FSPTH field (FileInterp)
    [1, 'File (type)',                  ['FULL_VERTEX',  'IS_SPECIAL'],  ['TYPE_'],  [('BLNGS',  'HOME_')], 'FSFIL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],  'FILE_ICON_PATH',         'FILE_SIID'],
]

# hand-written data migrations: graph version --> C++ statement run when the graph is upgraded to that version
# (from GraphInit::data_migration_step(), called by StorageStatic::storeSetUp() AFTER set_pseudo_constants(), so that the
# migration code can use the *_SIID constants; the structural upgrade steps v_xx_to_yy() run before). A version may have only
# a data migration (no new rows): its v_xx_to_yy() is then empty
# The TEI migrations are in the C layer (not linked in all the executables using this file): registered by main() with
# StorageStatic::registerDataMigration()
g_data_migrations = {
    # composite text/work keys, GUIDs (TEIID) of the TEI elements, name/term keys only in @ref: TEIInterface::migrateToGuids()
    4: 'M1Store::StorageStatic::runRegisteredMigration(4);',
}

g_declaration_template = """
#include "m1A_constants.h"

namespace M1Env{

__EXTERN_DECL__

    /// latest graph version (highest version number in g_special_vertices / g_vertices of gen_graph_init.py)
    const unsigned int GRAPH_LATEST_VERSION = __LATEST_VERSION__;

    class GraphInit{
        public:
            static void set_pseudo_constants();
            static void dbg_dump_pseudo_constants();
            static void init_base();
__UPGRADE_DECL__
            static QList<M1Env::SpecialItemID> cm_gram_attr_list; 
    };
    
} // end namespace M1Env
"""

g_implementation_template = """
#include "m1B_graph_init.h"
#include "m1B_store.h"
#include "m1B_lv2_item.h"

__PSEUDO_DECLARE__

void M1Env::GraphInit::set_pseudo_constants(){
    __PSEUDO_INIT__
}

void M1Env::GraphInit::dbg_dump_pseudo_constants(){
    qCDebug(g_cat_silence) << QString("================ Constants dump ========");

    __PSEUDO_DUMP__
}

void M1Env::GraphInit::init_base(){
    __INIT_BASE__
}
__UPGRADE_IMPL__"""

def do_plato():
    print('\n================ Plato =====================')
    l_plato_code = ''

    with open('republic.json', 'r') as f:
        l_republic = json.load(f)
    print('Lemmas:', len(l_republic['Lemmas']))
    print('Forms :', len(l_republic['Forms']))
    print('Notes :', len(l_republic['Notes']))
    print('Shorey:', len(l_republic['Versions']['Shorey']))
    print('Jowett:', len(l_republic['Versions']['Jowett']))
    print('Greek :', len(l_republic['Versions']['Greek']))

    l_title = l_republic['Title']
    l_plato_code += (f'    // creation of Republic text node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic text node");\n' +
                     f'    M1Store::Item_lv2* l_republic = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "{l_title} (Dialogue)");\n')
    l_plato_code += '    l_republic->setType("TEXT_");\n\n'
    l_plato_code += '    l_republic->linkTo(M1Store::Item_lv2::getExisting("REPRT"), "BLNGS");\n\n'
    l_plato_code += (f'    // creation of Plato Person node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Plato node");\n' +
                     f'    M1Store::Item_lv2* l_plato = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Plato, son of Ariston of Collytus");\n')
    l_plato_code += '    l_plato->setType("PERSN");\n'
    l_plato_code += '    l_republic->linkTo(l_plato, "WRTBY");\n\n'

    # Notes
    l_plato_code += (f'    // creation of Republic text notes node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic text node");\n' +
                     f'    M1Store::Item_lv2* l_republic_notes = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Notes");\n')
    l_plato_code += '    l_republic_notes->setType("FOLDR");\n'
    # l_plato_code +=   '    l_republic_notes->linkTo(l_republic, "BLNGS");\n\n'
    l_plato_code += '    l_republic->linkTo(l_republic_notes, "OWNS_");\n\n'

    l_plato_code += f'    M1Store::Item_lv2* l_note_array[{len(l_republic["Notes"])}];\n'
    l_note_id = 0
    for l_note_key in l_republic["Notes"]:
        l_note_txt = l_republic["Notes"][l_note_key][0]
        l_plato_code += (f'    // creation of note <{l_note_key}>\n' +
                         f'    qCDebug(g_cat_silence) << QString("Creating note <{l_note_key}>");\n' +
                         f'    l_note_array[{l_note_id}] = M1Store::Item_lv2::getNew(\n' +
                         f'        // vertex flags\n' +
                         f'        M1Env::FULL_VERTEX,\n' +
                         f'        // label\n' +
                         f'        "{l_note_txt}");\n')
        l_plato_code += f'    l_note_array[{l_note_id}]->setType("TXTNT");\n'
        l_plato_code += f'    l_note_array[{l_note_id}]->linkTo(l_republic_notes, "BLNGS");\n\n'
        l_note_id += 1

    # Lemmas
    l_plato_code += f'    M1Store::Item_lv2* l_lemma_array[{len(l_republic["Lemmas"])}];\n'
    l_lemma_id = 0
    l_lemma_key_2_id = dict()
    for l_lemma_key in sorted(l_republic["Lemmas"].keys(), reverse=True):
        l_lemma_key_2_id[l_lemma_key] = l_lemma_id
        l_lemma_txt = l_republic["Lemmas"][l_lemma_key]['Text']
        l_lemma_pos = l_republic["Lemmas"][l_lemma_key]['Pos']
        l_plato_code += (f'    // creation of lemma <{l_lemma_key}>\n' +
                         f'    qCDebug(g_cat_silence) << QString("Creating lemma <{l_lemma_key}>");\n' +
                         f'    l_lemma_array[{l_lemma_id}] = M1Store::Item_lv2::getNew(\n' +
                         f'        // vertex flags\n' +
                         f'        M1Env::FULL_VERTEX,\n' +
                         f'        // label\n' +
                         f'        "{l_lemma_txt}");\n')
        l_plato_code += f'    l_lemma_array[{l_lemma_id}]->setType("LEMMA");\n'
        # l_plato_code += f'    l_lemma_array[{l_lemma_id}]->setType("{l_pos_2_mn[l_lemma_pos]}");\n\n'
        l_plato_code += f'    l_lemma_array[{l_lemma_id}]->setType("{l_lemma_pos}");\n\n'
        l_lemma_id += 1

    # forms
    l_plato_code += f'    M1Store::Item_lv2* l_form_array[{len(l_republic["Forms"].keys())}];\n'
    l_form_id = 0
    l_form_key_2_id = dict()
    for l_form_key in l_republic["Forms"].keys():
        l_form_key_2_id[l_form_key] = l_form_id
        l_form_txt = l_republic["Forms"][l_form_key]['Text']
        l_form_tag = l_republic["Forms"][l_form_key]['Tag']
        l_plato_code += (f'    // creation of form <{l_form_key}>\n' +
                         f'    qCDebug(g_cat_silence) << QString("Creating form <{l_form_key}>");\n' +
                         f'    l_form_array[{l_form_id}] = M1Store::Item_lv2::getNew(\n' +
                         f'        // vertex flags\n' +
                         f'        M1Env::FULL_VERTEX,\n' +
                         f'        // label\n' +
                         f'        "{l_form_txt}");\n')
        l_plato_code += f'    l_form_array[{l_form_id}]->setType("WFORM");\n'
        # l_tag_mn = l_tag_2_mn[l_form_tag] if l_form_tag in l_tag_2_mn.keys() else l_pos_2_mn[l_form_tag]
        l_tag_mn = l_form_tag
        l_plato_code += f'    l_form_array[{l_form_id}]->setType("{l_tag_mn}");\n'
        for l_lemma_key in l_republic["Forms"][l_form_key]['LemmaKey']:
            l_lemma_id = l_lemma_key_2_id[l_lemma_key]
            l_plato_code += f'    l_form_array[{l_form_id}]->linkTo(l_lemma_array[{l_lemma_id}], "BLNGS");\n'

        l_form_id += 1
        l_plato_code += "\n"

    # books
    l_plato_code += (f'    // creation of Republic books node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic books node");\n' +
                     f'    M1Store::Item_lv2* l_republic_books = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Books");\n')
    l_plato_code += '    l_republic_books->setType("FOLDR");\n'
    l_plato_code += '    l_republic->linkTo(l_republic_books, "OWNS_");\n\n'
    l_plato_code += '    M1Store::Item_lv2* l_book[10];\n'
    for l_book_num in range(10, 0, -1):
        l_plato_code += (f'    // creation of Republic book {l_book_num} node\n' +
                         f'    qCDebug(g_cat_silence) << QString("Creating Republic book {l_book_num} node");\n' +
                         f'    l_book[{l_book_num - 1}] = M1Store::Item_lv2::getNew(\n' +
                         f'        // vertex flags\n' +
                         f'        M1Env::FULL_VERTEX,\n' +
                         f'        // label\n' +
                         f'        "Book {l_book_num}");\n')
        l_plato_code += f'    l_book[{l_book_num - 1}]->setType("TXTBK");\n'
        l_plato_code += f'    l_republic_books->linkTo(l_book[{l_book_num - 1}], "OWNS_");\n\n'

    # Sections
    l_plato_code += (f'    // creation of Republic sections node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic sections node");\n' +
                     f'    M1Store::Item_lv2* l_republic_sections = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Stephanus Section");\n')
    l_plato_code += '    l_republic_sections->setType("FOLDR");\n'
    l_plato_code += '    l_republic->linkTo(l_republic_sections, "OWNS_");\n\n'

    # Highlights folder
    l_plato_code += (f'    // creation of Republic highlights node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic highlights folder");\n' +
                     f'    M1Store::Item_lv2* l_republic_highlights = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Highlights");\n')
    l_plato_code += '    l_republic_highlights->setType("FOLDR");\n'
    l_plato_code += '    l_republic_highlights->setType("TXHLF");\n'
    l_plato_code += '    l_republic->linkTo(l_republic_highlights, "OWNS_");\n\n'

    # Highlights categories folder
    l_plato_code += (f'    // creation of Republic highlight categories node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic highlight categories folder");\n' +
                     f'    M1Store::Item_lv2* l_republic_highlight_cat = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Highlight categories");\n')
    l_plato_code += '    l_republic_highlight_cat->setType("FOLDR");\n'
    l_plato_code += '    l_republic_highlight_cat->setType("TXHCF");\n'
    l_plato_code += '    l_republic->linkTo(l_republic_highlight_cat, "OWNS_");\n\n'

    # example highlights categories HLCLR
    l_plato_code += (f'    // creation of example highlights categories\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating example Republic highlight categories");\n' +
                     f'    M1Store::Item_lv2* l_republic_highlight_cat_1 = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX | M1Env::IS_SPECIAL,\n' +
                     f'        // label\n' +
                     f'        "Category 1",\n' +
                     f'        // Special Item flag\n' +
                     f'        M1Env::SI_IS_TYPE | M1Env::SI_REQUIRES_EDGE,\n' +
                     f'        // mnemonic\n' +
                     f'        "RCTG1",\n' +
                     f'        // icon path\n' +
                     f'        nullptr);\n')
    l_plato_code += '    l_republic_highlight_cat_1->setType("TYPE_");\n'
    l_plato_code += '    l_republic_highlight_cat_1->setType("TXHLC");\n'
    l_plato_code += f'    l_republic_highlight_cat_1->setFieldVertex("#f78a38", M1Env::HLCLR_SIID);\n'  # light orange
    l_plato_code += '    l_republic_highlight_cat->linkTo(l_republic_highlight_cat_1, "OWNS_");\n\n'

    l_plato_code += (f'    M1Store::Item_lv2* l_republic_highlight_cat_2 = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX | M1Env::IS_SPECIAL,\n' +
                     f'        // label\n' +
                     f'        "Category 2",\n' +
                     f'        // Special Item flag\n' +
                     f'        M1Env::SI_IS_TYPE | M1Env::SI_REQUIRES_EDGE,\n' +
                     f'        // mnemonic\n' +
                     f'        "RCTG2",\n' +
                     f'        // icon path\n' +
                     f'        nullptr);\n')
    l_plato_code += '    l_republic_highlight_cat_2->setType("TYPE_");\n'
    l_plato_code += '    l_republic_highlight_cat_2->setType("TXHLC");\n'
    l_plato_code += f'    l_republic_highlight_cat_2->setFieldVertex("#3883f7", M1Env::HLCLR_SIID);\n'  # light blue
    l_plato_code += '    l_republic_highlight_cat->linkTo(l_republic_highlight_cat_2, "OWNS_");\n\n'

    l_section_list = l_republic["Sections"]
    l_plato_code += f'    M1Store::Item_lv2* l_stephanus_array[{len(l_section_list)}];\n'
    l_stephanus_2_id = dict()
    l_stephanus_id = 0
    for l_stephanus in l_section_list:
        l_stephanus_2_id[l_stephanus] = l_stephanus_id
        l_plato_code += (f'    // creation of section <{l_stephanus}>\n' +
                         f'    qCDebug(g_cat_silence) << QString("Creating section <{l_stephanus}>");\n' +
                         f'    l_stephanus_array[{l_stephanus_id}] = M1Store::Item_lv2::getNew(\n' +
                         f'        // vertex flags\n' +
                         f'        M1Env::FULL_VERTEX,\n' +
                         f'        // label\n' +
                         f'        "{l_stephanus}");\n')
        l_plato_code += f'    l_stephanus_array[{l_stephanus_id}]->setType("STPSC");\n\n'
        l_stephanus_id += 1

    # Occurences
    l_plato_code += (f'    // creation of Republic versions node\n' +
                     f'    qCDebug(g_cat_silence) << QString("Creating Republic versions node");\n' +
                     f'    M1Store::Item_lv2* l_republic_versions = M1Store::Item_lv2::getNew(\n' +
                     f'        // vertex flags\n' +
                     f'        M1Env::FULL_VERTEX,\n' +
                     f'        // label\n' +
                     f'        "Versions");\n')
    l_plato_code += '    l_republic_versions->setType("FOLDR");\n'
    l_plato_code += '    l_republic->linkTo(l_republic_versions, "OWNS_");\n\n'

    l_plato_code += '    M1Store::Item_lv2* l_cur_occ = nullptr;\n'
    l_plato_code += '    M1Store::Item_lv2* l_cur_ver_occ = nullptr;\n'
    l_plato_code += '    M1Store::Item_lv2* l_cur_book_sentence = nullptr;\n'
    l_plato_code += '    M1Store::Item_lv2* l_cur_sentence_occ = nullptr;\n'
    l_plato_code += '    M1Store::Item_lv2* l_cur_sentence = nullptr;\n'
    for l_version in l_republic['Versions'].keys():
        l_mnemo_ver = f'RV{re.sub("[aeiou]", "", l_version).upper()}'[:5]
        l_plato_code += (f'    // creation of Republic version {l_version} node\n' +
                         f'    qCDebug(g_cat_silence) << QString("Creating Republic version {l_version} node");\n' +
                         f'    M1Store::Item_lv2* l_version_{l_version.lower()} = M1Store::Item_lv2::getNew(\n' +
                         f'        // vertex flags\n' +
                         f'        M1Env::FULL_VERTEX | M1Env::IS_SPECIAL,\n' +
                         f'        // label\n' +
                         f'        "{l_version} v.",\n' +
                         f'        // Special Item flags\n' +
                         f'        SI_IS_TYPE  | M1Env::SI_REQUIRES_EDGE,\n' +
                         f'        // mnemonic\n' +
                         f'        "{l_mnemo_ver}",\n' +
                         f'        // icon path\n' +
                         f'        FOLDER_ICON_PATH);\n')
        l_plato_code += f'    l_version_{l_version.lower()}->setType("TYPE_");\n'
        l_plato_code += f'    l_version_{l_version.lower()}->setType("TXTVR");\n'
        l_plato_code += f'    l_republic_versions->linkTo(l_version_{l_version.lower()}, "OWNS_");\n\n'

        l_plato_code += '    l_cur_ver_occ = nullptr;\n'
        # l_plato_code += '    l_cur_book_sentence = nullptr;\n'
        l_plato_code += '    l_cur_sentence_occ = nullptr;\n'
        l_plato_code += '    l_cur_sentence = nullptr;\n'

        l_cur_bknum = 0
        l_cur_sent = 0
        for l_occ_key in sorted(l_republic['Versions'][l_version].keys()):
            l_occ = l_republic['Versions'][l_version][l_occ_key]
            l_form_key = l_occ['FormKey']
            l_form_id = l_form_key_2_id[l_form_key]
            l_plato_code += (f'    // creation of Republic occurrence {l_occ_key} node\n' +
                             f'    qCDebug(g_cat_silence) << QString("Creating Republic occurrence {l_occ_key} node");\n' +
                             f'    l_cur_occ = l_republic->linkTo(l_form_array[{l_form_id}]->item_id(), "OCCUR", l_cur_occ, false);\n')
            l_plato_code += f'    l_cur_occ->linkTo(l_cur_occ, "AUTO_");\n'
            l_plato_code += f'    l_cur_occ->setText_lv1("{l_occ_key[:15]}");\n'
            l_plato_code += f'    l_cur_occ->setType("{l_mnemo_ver}");\n'
            l_plato_code += f'    l_form_array[{l_form_id}]->linkTo(l_cur_occ, "OWNS_");\n'
            # setTarget
            # l_plato_code += f'    l_cur_occ->setTarget(l_form_array[{l_form_id}]->item_id());\n'
            l_occ_text = l_occ['Text']
            if re.search('[A-Z]', l_occ_text):
                l_plato_code += f'    l_cur_occ->setFieldEdge("true", M1Env::CAPTL_SIID);\n'
            l_occ_pctl = l_occ['PunctLeft']
            if len(l_occ_pctl) > 0:
                l_plato_code += f'    l_cur_occ->setFieldEdge("{l_occ_pctl}", M1Env::PCTLF_SIID);\n'
            l_occ_pctr = l_occ['PunctRight']
            if len(l_occ_pctr) > 0:
                l_plato_code += f'    l_cur_occ->setFieldEdge("{l_occ_pctr}", M1Env::PCTRT_SIID);\n'
            l_occ_section = l_occ['NewSection']
            if len(l_occ_section) > 0:
                l_plato_code += f'    l_stephanus_array[{l_stephanus_2_id[l_occ_section]}]->linkTo(l_cur_occ, "OWNS_");\n'

            l_occ_pos = l_occ['Pos']
            if len(l_occ_pos) > 0:
                # l_mn_pos = l_pos_2_mn[l_occ_pos]
                l_mn_pos = l_occ_pos
                l_plato_code += f'    l_cur_occ->setType("{l_mn_pos}");\n'
            l_occ_tag = l_occ['Tag']
            if len(l_occ_tag) > 0:
                try:
                    l_mn_tag = l_tag_2_mn[l_occ_tag]
                    l_plato_code += f'    l_cur_occ->setType("{l_mn_tag}");\n'
                except KeyError:
                    pass
            l_occ_grammar = l_occ['Grammar']
            if l_occ_grammar:
                print(l_occ_grammar)
                for l_attr_name, l_attr_value in l_occ_grammar.items():
                    l_attr_key = f'{l_attr_name}-{l_attr_value}'
                    # l_plato_code += f'    l_cur_occ->setType("{l_attr_2_mn[l_attr_key]}");\n'
                    l_plato_code += f'    l_cur_occ->setType("{l_attr_key}");\n'

            # toto = dict()
            # print(toto.items())
            l_occ_bknum = int(l_occ['BookNumber'])
            if l_occ_bknum > 0:
                l_cur_bknum = l_occ_bknum
            l_occ_spos = l_occ['SentencePos']
            if len(l_occ_spos) > 0:
                l_plato_code += f'    l_cur_occ->setFieldEdge("{l_occ_spos}", M1Env::STPOS_SIID);\n'
            if l_occ_spos == 'SS':
                l_sentence_name = f'{l_version} - Sentence {l_cur_sent + 1}'
                l_cur_sent += 1
                l_plato_code += (f'    // creation of Republic sentence <{l_sentence_name}> node\n' +
                                 f'    qCDebug(g_cat_silence) << QString("Creating Republic sentence <{l_sentence_name}> node");\n' +
                                 f'    l_cur_sentence = M1Store::Item_lv2::getNew(\n' +
                                 f'        // vertex flags\n' +
                                 f'        M1Env::FULL_VERTEX,\n' +
                                 f'        // label\n' +
                                 f'        "{l_sentence_name}");\n')
                l_plato_code += f'    l_cur_sentence->setType("TXSNT");\n'
                l_plato_code += f'    l_cur_sentence->setType("{l_mnemo_ver}");\n'
                l_plato_code += f'    l_cur_book_sentence = l_book[{l_cur_bknum - 1}]->linkTo(l_cur_sentence, "OWNS_", l_cur_book_sentence, false);\n'
                l_plato_code += '    l_cur_sentence_occ = nullptr;\n'

            # l_plato_code += f'    l_cur_ver_occ = l_version_{l_version.lower()}->linkTo(l_cur_occ, "OWNS_", l_cur_ver_occ, false);\n'
            l_plato_code += f'    l_cur_sentence_occ = l_cur_sentence->linkTo(l_cur_occ, "OWNS_", l_cur_sentence_occ, false);\n'

            l_plato_code += "\n"

    with open('plato_code.cpp', "w") as l_fout:
        l_fout.write(l_plato_code)


# max number of UTF-8 bytes in M1Store::SpecialItem::m_label (SPECIAL_ITEM_LABEL_LEN - 1 for the \\0 terminator)
SPECIAL_ITEM_LABEL_MAX_BYTES = 38

def check_si_label(p_mnemo, p_label, p_fatal):
    """
    Check that a special item label fits in M1Store::SpecialItem::m_label.
    :param p_mnemo: mnemonic (for the message)
    :param p_label: the label
    :param p_fatal: if True, raise an exception if too long; otherwise print a warning (the C++ side truncates)
    """
    l_len = len(p_label.encode('utf-8'))
    if l_len > SPECIAL_ITEM_LABEL_MAX_BYTES:
        l_msg = f'[{p_mnemo}] label "{p_label}" is {l_len} bytes long (max {SPECIAL_ITEM_LABEL_MAX_BYTES})'
        if p_fatal:
            raise ValueError(l_msg)
        print(f'WARNING: {l_msg} --> will be truncated in SpecialItem::m_label')

def c_string(p_text):
    """
    :param p_text: a Python string
    :return: a C string literal with \\ and " escaped
    """
    return '"' + p_text.replace('\\', '\\\\').replace('"', '\\"') + '"'

# ------------- main() -------------------------------------------------------------------------------------------------
if __name__ == '__main__':
    # gita
    # g_vertices += g_vertices_gita
    # g_special_vertices += g_special_vertices_gita

    l_attr_2_mn = dict()
    l_attr_class_ssid_list = []
    # Grammar attributes -----------------------------------------------------------------------------------------------
    for l_name_class, l_label_class, l_val_list in g_attr_values:
        l_mn_class = (re.sub(r'[a-z]', '', l_name_class) + re.sub(r'[aeiouA-Z]', '', l_name_class).upper())
        if len(l_mn_class) < 5:
            l_mn_class = l_name_class.upper()
        l_mn_class = (l_mn_class + '_' * 5)[:5]
        print(l_mn_class, l_name_class)

        # ['Email Inbox', ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  '_MSG_')], 'EMAIL', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], None, 'EMAIL_TYPE_SIID'],
        # l_vertex_label = (f'[{l_name_class}]-{l_label_class}'[:64]
        #                           if l_name_class.lower() != l_label_class.lower()
        #                           else l_name_class[:64])
        l_vertex_label = l_label_class.capitalize()
        l_ssid_attr = f'{l_mn_class}_SIID'
        l_attr_class_ssid_list.append(l_ssid_attr)
        g_vertices.append([
            1,
            l_vertex_label,
            ['FULL_VERTEX',  'IS_SPECIAL'],
            ['TYPE_', 'GRATT'],
            None,
            l_mn_class,
            ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
            'FOLDER_ICON_PATH',
            l_ssid_attr])

        # [('Ex', 'CLSEX', 'exclusive'), ('In', 'CLSIN', 'inclusive')]
        for l_name_attr, l_mn_attr, l_label_attr in l_val_list:
            l_attr_key = f'{l_name_class}-{l_name_attr}'
            l_attr_2_mn[l_attr_key] = l_mn_attr

            l_vertex_label = f'[{l_name_attr}]-{l_label_attr}'[:62] \
                if l_name_attr.lower() != l_label_attr.lower() \
                else l_name_attr[:62]

            g_vertices.append([
                1,
                l_vertex_label,
                ['FULL_VERTEX',  'IS_SPECIAL'],
                ['TYPE_', l_mn_class, 'GRATV'],
                None,
                l_mn_attr,
                ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
                'FOLDER_ICON_PATH',
                None])

    l_mnemo_dict = dict()
    def add_mnemo(p_mn):
        global l_mnemo_dict
        l_mnemo_dict[p_mn] = l_mnemo_dict.setdefault(p_mn, 0) + 1

    # Tag & Pos --------------------------------------------------------------------------------------------------------
    l_pos_2_mn = dict()
    for l_mn, l_pos, l_label in g_nlp_pos_list:
        l_pos_2_mn[l_pos] = l_mn
        # ['NLP Tag code (type)', ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'HOME_')], 'NLTAG', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'ENTITY_ICON_PATH', 'NLTAG_SIID'],
        g_vertices.append([
            1,
            f'{l_pos}-{l_label}',
            ['FULL_VERTEX', 'IS_SPECIAL'],
            ['TYPE_', 'NLPOS'],
            None,
            l_mn,
            ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
            None,
            f'{l_mn}_SIID'
        ])

    l_tag_2_mn = dict()
    for l_mn, l_tag, l_label in g_nlp_tag_list:
        l_tag_2_mn[l_tag] = l_mn
        # ['NLP Tag code (type)', ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'HOME_')], 'NLTAG', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'ENTITY_ICON_PATH', 'NLTAG_SIID'],
        g_vertices.append([
            1,
            f'{l_tag}-{l_label}',
            ['FULL_VERTEX', 'IS_SPECIAL'],
            ['TYPE_', 'NLTAG'],
            None,
            l_mn,
            ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
            None,
            f'{l_mn}_SIID'
        ])

    # |---------|---------|---------|---------|---------|---------|               |---------|---------|---------| |---------|---------|---------|      |---------|---------|---------|
    # l_version, l_label,            l_vertex_flag_list,              l_type_list, l_edges               l_mnemo, l_si_flag_list,                      l_icon_path,              l_pseudo_constant
    for l_version, l_label, l_vertex_flag_list, l_type_list, l_edges, l_mnemo, l_si_flag_list, l_icon_path, l_pseudo_constant in g_vertices:
        print(f'{l_label:80} {str(l_vertex_flag_list):30} {l_type_list} {str(l_edges):25} {l_mnemo} {str(l_si_flag_list):35} {str(l_icon_path):25} {l_pseudo_constant}')

    # Ancillaries
    l_initialization = ''
    l_dump = ''
    l_declaration = ''
    l_extern_declaration = ''
    for l_version, l_mnemo, _, _, _, l_pseudo_constant, l_reciprocal, l_comment in g_special_vertices:
        l_extern_declaration += f'// [{l_mnemo}] {l_comment}\nextern M1Env::SpecialItemID {l_pseudo_constant};\n'
        l_declaration += f'// [{l_mnemo}] {l_comment}\nM1Env::SpecialItemID M1Env::{l_pseudo_constant} = G_NONEX_SI_ID;\n'
        l_initialization += f'    M1Env::{l_pseudo_constant} = M1Store::StorageStatic::getSpecialID("{l_mnemo}");\n'
        l_dump += f'    qCDebug(g_cat_silence) << QString("0x%1 M1Env::{l_pseudo_constant} <-- %2").arg(M1Store::StorageStatic::getSpecialID("{l_mnemo}"), 4, 16, QChar(\'0\')).arg("{l_mnemo}");\n'
        add_mnemo(l_mnemo)
        if l_reciprocal:
            l_mnemo_r, _, l_flags_r, l_icon_path_r, l_pseudo_constant_r = l_reciprocal
            add_mnemo(l_mnemo_r)
            l_extern_declaration += (f'// [{l_mnemo_r}] {l_comment} (reciprocal of {l_mnemo} above))\n' +
                                     f'extern M1Env::SpecialItemID {l_pseudo_constant_r};\n')
            l_declaration += (f'// [{l_mnemo_r}] {l_comment} (reciprocal of {l_mnemo} above))\n' +
                              f'M1Env::SpecialItemID M1Env::{l_pseudo_constant_r} = G_NONEX_SI_ID;\n')
            l_initialization += f'    M1Env::{l_pseudo_constant_r} = M1Store::StorageStatic::getSpecialID("{l_mnemo_r}");\n'

    l_extern_declaration += '\n'
    l_declaration += '\n'
    for l_version, l_label, _, _, _, l_mnemo, _, _, l_pseudo_constant in g_vertices:
        add_mnemo(l_mnemo)
        if l_pseudo_constant:
            l_extern_declaration += f'// [{l_mnemo}] Special Vertex ID of "{l_label}"\nextern M1Env::SpecialItemID {l_pseudo_constant};\n'
            l_declaration += f'M1Env::SpecialItemID M1Env::{l_pseudo_constant} = G_NONEX_SI_ID;\n'
            l_initialization += f'    M1Env::{l_pseudo_constant} = M1Store::StorageStatic::getSpecialID("{l_mnemo}");\n'

    # print(l_extern_declaration)
    # print(l_declaration)
    # print(l_initialization)

    # versions
    l_version_set = {l_row[0] for l_row in g_special_vertices} | {l_row[0] for l_row in g_vertices} | set(g_data_migrations.keys())
    for l_v in l_version_set:
        if not isinstance(l_v, int) or l_v < 1:
            print(f'ERROR: invalid version number {l_v!r} (must be an integer >= 1)')
            sys.exit(1)
    l_latest_version = max(l_version_set)
    # one code string per version (1 --> init_base(), n > 1 --> v_<n-1>_to_<n>())
    l_version_code = {l_v: '' for l_v in range(1, l_latest_version + 1)}

    # main code
    for l_version, l_mnemo, l_label, l_flags, l_icon_path, _, l_reciprocal, l_comment in g_special_vertices:
        l_base_code = ''
        check_si_label(l_mnemo, l_label, p_fatal=True)
        if isinstance(l_flags, list):
            l_flags = ' | '.join(l_flags)
        l_icon_path = f'M1Env::{l_icon_path}' if l_icon_path else 'nullptr'
        if l_reciprocal:
            l_mnemo_r, l_label_r, l_flags_r, l_icon_path_r, l_pseudo_constant_r = l_reciprocal
            check_si_label(l_mnemo_r, l_label_r, p_fatal=True)
            if isinstance(l_flags_r, list):
                l_flags_r = ' | '.join(l_flags_r)
            l_icon_path_r = f'M1Env::{l_icon_path_r}' if l_icon_path_r else 'nullptr'
            l_base_code += (f'    // {l_comment}\n' +
                            f'    M1Store::StorageStatic::getNewSpecialWithReciprocal({l_flags},\n' +
                            f'        "{l_mnemo}", {l_icon_path},\n' +
                            f'        "{l_mnemo_r}", {l_icon_path_r},\n' +
                            f'        {l_flags_r},\n' +
                            f'        {c_string(l_label)}, {c_string(l_label_r)});\n')
        else:
            l_base_code += (f'    // {l_comment}\n    M1Store::StorageStatic::getNewSpecialNoItem({l_flags}, "{l_mnemo}", {l_icon_path}, ' +
                            f'{c_string(l_label)});\n')
        l_version_code[l_version] += l_base_code

    for l_v in l_version_code.keys():
        l_version_code[l_v] += '\n'
    # mnemonic --> local variable name, per version (each version is generated as a separate method)
    l_mnemo_2_var = {l_v: dict() for l_v in l_version_code.keys()}
    for l_version, l_label, l_vertex_flag_list, l_type_list, l_edges, l_mnemo, l_si_flag_list, l_icon_path, l_pseudo_constant in g_vertices:
        l_base_code = ''
        if l_mnemo:
            # item label is passed on to the special item by Item_lv2::getNew() --> just warn if it will be truncated there
            check_si_label(l_mnemo, l_label, p_fatal=False)
        l_var_name = 'l_' + l_mnemo.replace('_', '').lower()
        l_vertex_flag_string = ' | '.join([f'M1Env::{l_flag}' for l_flag in l_vertex_flag_list])
        l_debug_label = f'[{l_mnemo}]-{l_label}' if l_mnemo else f'{l_label}'
        l_base_code += (f'    // creation of "{l_label}"\n' +
                        f'    qCDebug(g_cat_silence) << QString("Creating <{l_debug_label}> item");\n' +
                        f'    M1Store::Item_lv2* {l_var_name} = M1Store::Item_lv2::getNew(\n' +
                        f'        // vertex flags\n' +
                        f'        {l_vertex_flag_string},\n' +
                        f'        // label\n' +
                        f'        "{l_label}"')
        if not l_mnemo:
            l_base_code += ');\n'
        else:
            l_base_code += ',\n'
            l_mnemo_2_var[l_version][l_mnemo] = l_var_name
            l_si_flag_string = '0' if l_si_flag_list == '0' else ' | '.join([f'M1Env::{l_flag}' for l_flag in l_si_flag_list])
            l_icon_path = f'M1Env::{l_icon_path}' if l_icon_path else 'nullptr'
            l_base_code += (
                    f'        // Special Item flag\n' +
                    f'        {l_si_flag_string},\n' +
                    f'        // mnemonic\n' +
                    f'        "{l_mnemo}",\n' +
                    f'        // icon path\n' +
                    f'        {l_icon_path});\n')

        for l_type_mnemo in l_type_list:
            l_base_code += f'    {l_var_name}->setType("{l_type_mnemo}");\n'
        if l_edges:
            for l_edge_type, l_dest_mnemo in l_edges:
                if l_dest_mnemo in l_mnemo_2_var[l_version]:
                    # created earlier in the same method --> local variable
                    l_dest = l_mnemo_2_var[l_version][l_dest_mnemo]
                else:
                    # created by an earlier version --> must be retrieved from the graph
                    l_dest = f'M1Store::Item_lv2::getExisting("{l_dest_mnemo}")'
                l_base_code += f'    {l_var_name}->linkTo({l_dest}, "{l_edge_type}", nullptr, true);\n'
        l_base_code += '\n'
        l_version_code[l_version] += l_base_code

    # upgrade methods v_xx_to_yy() + dispatcher
    l_upgrade_decl = ''
    l_upgrade_impl = ''
    l_dispatch = ''
    for l_v in range(2, l_latest_version + 1):
        l_method = f'v_{l_v - 1:02d}_to_{l_v:02d}'
        l_upgrade_decl += f'            static void {l_method}();\n'
        l_code = l_version_code[l_v].strip()
        l_upgrade_impl += (f'\n/**\n * @brief graph upgrade from version {l_v - 1} to version {l_v}\n */\n' +
                           f'void M1Env::GraphInit::{l_method}(){{\n' +
                           (f'    {l_code}\n' if l_code else '') + '}\n')
        l_dispatch += f'        case {l_v - 1}: {l_method}(); break;\n'
    l_upgrade_decl += '            static void upgrade_step(unsigned int p_from_version);\n'
    l_upgrade_decl += '            static int refresh_icon_paths();\n'
    l_upgrade_decl += '            static void data_migration_step(unsigned int p_to_version);\n'
    l_upgrade_impl += ('\n/**\n * @brief performs the single upgrade step from version p_from_version to p_from_version + 1\n */\n' +
                       'void M1Env::GraphInit::upgrade_step(unsigned int p_from_version){\n' +
                       '    switch(p_from_version){\n' + l_dispatch +
                       '        default: qFatal("GraphInit::upgrade_step(): no upgrade from version %u", p_from_version);\n' +
                       '    }\n}\n')
    # hand-written data migrations dispatcher (see g_data_migrations)
    l_upgrade_impl += ('\n/**\n * @brief hand-written data migration of version p_to_version, if any (run after set_pseudo_constants())\n */\n' +
                       'void M1Env::GraphInit::data_migration_step(unsigned int p_to_version){\n' +
                       '    switch(p_to_version){\n' +
                       ''.join(f'        case {l_v}: {g_data_migrations[l_v]}\n            break;\n' for l_v in sorted(g_data_migrations)) +
                       '        default: break;\n    }\n}\n')
    # icon paths of all the special items above, refreshed from the source code at each launch (the paths stored at
    # creation time are otherwise kept forever): (mnemonic, icon path constant or None --> UNKOWN_ICON_PATH, as at creation)
    l_icon_rows = []
    for _, l_mnemo, _, _, l_icon_path, _, l_reciprocal, _ in g_special_vertices:
        l_icon_rows.append((l_mnemo, l_icon_path))
        if l_reciprocal:
            l_icon_rows.append((l_reciprocal[0], l_reciprocal[3]))
    for _, _, _, _, _, l_mnemo, _, l_icon_path, _ in g_vertices:
        if l_mnemo:
            l_icon_rows.append((l_mnemo, l_icon_path))
    l_upgrade_impl += ('\n/**\n * @brief resets the icon paths of the special items of this file to their source-code values (called at each launch)\n' +
                       ' * @return the number of icon paths changed\n */\n' +
                       'int M1Env::GraphInit::refresh_icon_paths(){\n' +
                       '    int l_changed = 0;\n' +
                       ''.join(f'    if(M1Store::StorageStatic::setIconPath("{l_mn}", M1Env::{l_ip if l_ip else "UNKOWN_ICON_PATH"})) l_changed++;\n'
                               for l_mn, l_ip in l_icon_rows) +
                       '    return l_changed;\n}\n')
    l_base_code = l_version_code[1]

    with open('m1_src/m1B_graph_init.h', 'w') as l_fout:
        l_fout.write(g_declaration_template
                     .replace('__EXTERN_DECL__', l_extern_declaration)
                     .replace('__LATEST_VERSION__', str(l_latest_version))
                     .replace('__UPGRADE_DECL__', l_upgrade_decl.rstrip('\n')))

    # QList<M1Env::SpecialItemID> cm_gram_attr_list;
    l_declaration += 'QList<M1Env::SpecialItemID> M1Env::GraphInit::cm_gram_attr_list;\n'

    for l_ssid in l_attr_class_ssid_list:
        l_initialization += f'    M1Env::GraphInit::cm_gram_attr_list.append(M1Env::{l_ssid});\n'

    with open('m1_src/m1B_graph_init.cpp', 'w') as l_fout:
        l_fout.write(g_implementation_template
                     .replace('__PSEUDO_DECLARE__', l_declaration.strip())
                     .replace('__PSEUDO_DUMP__', l_dump.strip())
                     .replace('__PSEUDO_INIT__', l_initialization.strip())
                     .replace('__INIT_BASE__', l_base_code.strip())
                     .replace('__UPGRADE_IMPL__', l_upgrade_impl)
                     # .replace('__INIT_PLATO__', l_plato_code.strip())
                     # .replace('__INIT_PLATO__', ''))
                     )
    print('\n================ Duplicate Mnemonics =====================')
    for l_count, l_mn in sorted([(l_mnemo_dict[l_mn], l_mn) for l_mn in l_mnemo_dict.keys()]):
        if l_count > 1:
            print(l_mn, l_count)

    # Plato ------------------------------------------------------------------------------------------------------------
    # do_plato()

# g_special_vertices_gita = [
#     ['PRABH', 'SI_IS_TYPE', None,                      'TEXT_WFW_PRABUPADA_SIID',    None, 'Special Vertex ID (Vertex type) of Gita translation source: Prabhupada'],
#     ['SIVAN', 'SI_IS_TYPE', None,                      'TEXT_WFW_SIVANANDA_SIID',    None, 'Special Vertex ID (Vertex type) of Gita translation source: Sivananda'],
#     ['GAMBI', 'SI_IS_TYPE', None,                      'TEXT_WFW_GAMBIRANANDA_SIID', None, 'Special Vertex ID (Vertex type) of Gita translation source: Gambirananda'],
#     ['TRSLT', 'SI_IS_TYPE', None,                      'TEXT_WORD_TRANSLIT_SIID',    None, 'Gita transliteration field'],
#     ['DCTRF', 'SI_IS_TYPE', None,                      'TEXT_WORD_DICT_REF_SIID',    None, 'Gita dictionary ref. field'],
#     ['WFTRN', 'SI_IS_TYPE', None,                      'TEXT_WFW_TRANSL_SIID',       None, 'WfW unit Translation field'],
#     ['URLNK', 'SI_IS_TYPE', 'TEXT_URL_LINK_ICON_PATH', 'TEXT_URL_LINK_SIID',         None, 'Special Vertex ID (Vertex type) Url link'],
#     # --------------------------- HS2OB / OC2HB ---------------------------
#     ['HS2OB', 'SI_IS_TYPE', 'TW_SECTION_2_OCC_BEGIN_ICON_PATH', 'TW_SECTION_2_OCC_BEGIN_SIID',
#     ('OC2HB', 'SI_IS_TYPE', 'TW_SECTION_2_OCC_BEGIN_ICON_PATH', 'TW_REV_SECTION_2_OCC_BEGIN_SIID'), 'Special Vertex ID (Edge type) begin section + reciprocal'],
#     # --------------------------- HS2OE / OC2HE ---------------------------
#     ['HS2OE', 'SI_IS_TYPE', 'TW_SECTION_2_OCC_END_ICON_PATH',   'TW_SECTION_2_OCC_END_SIID',
#     ('OC2HE', 'SI_IS_TYPE', 'TW_SECTION_2_OCC_END_ICON_PATH',   'TW_REV_SECTION_2_OCC_END_SIID'), 'Special Vertex ID (Edge type) end section + reciprocal'],
# ]

# g_vertices_gita = [
# ['His Divine Grace A. C. Bhaktivedanta Swami Prabhupada', ['FULL_VERTEX',  'IS_SPECIAL'], ['PERSN'], [('BLNGS',  'BGRT_')], 'PPRAB', '0', None, None],
# ['Swami Sri Sivananda Saraswati'                        , ['FULL_VERTEX',  'IS_SPECIAL'], ['PERSN'], [('BLNGS',  'BGRT_')], 'PSIVA', '0', None, None],
# ['Swami Gambirananda',                                    ['FULL_VERTEX',  'IS_SPECIAL'], ['PERSN'], [('BLNGS',  'BGRT_')], 'PGAMB', '0', None, None],
# ['Sloka (type)',                                          ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'BGRT_')], 'TXSLK', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'], 'SLOKA_ICON_PATH', 'SLOKA_SIID'],
# ['Sloka Lines (type)',                                    ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'BGRT_')], 'SLKLN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
#  'TEXT_SLOKA_LINE_ICON_PATH', 'TEXT_SLOKA_LINE_SIID'],
# ['INRIA Dictionary Reference (type)',                     ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'BGRT_')], 'INRIA', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
#  'FOLDER_ICON_PATH', 'TEXT_WORD_DREF_INRIA_SIID'],
# ['Sloka Translation (type)',                              ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'BGRT_')], 'SLTRN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
#  'TEXT_SLOKA_TRANSLATION_ICON_PATH', 'TEXT_SLOKA_TRANSLATION_SIID'],
# ['Sloka Bhashya (type)',                                  ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'BGRT_')], 'SLBHS', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
#  'TEXT_SLOKA_BHASHYA_ICON_PATH', 'TEXT_SLOKA_BHASHYA_SIID'],
# ['WfW Translation Unit (type)',                           ['FULL_VERTEX',  'IS_SPECIAL'], ['TYPE_'], [('BLNGS',  'BGRT_')], 'TRLUN', ['SI_IS_TYPE', 'SI_REQUIRES_EDGE'],
#  'TEXT_WFW_UNIT_ICON_PATH', 'TEXT_WFW_UNIT_SIID'],
# ]

# g_declaration_template = """
# #include "m1A_constants.h"
#
# namespace M1Env{
#
# __EXTERN_DECL__
#
#     class GraphInit{
#         public:
#             static void set_pseudo_constants();
#             static void dbg_dump_pseudo_constants();
#             static void init_base();
#             static void init_plato();
#             static QList<M1Env::SpecialItemID> cm_gram_attr_list;
#     };
#
# } // end namespace M1Env
# """
#
# g_implementation_template = """
# #include "m1B_graph_init.h"
# #include "m1B_store.h"
# #include "m1B_lv2_item.h"
#
# __PSEUDO_DECLARE__
#
# void M1Env::GraphInit::set_pseudo_constants(){
#     __PSEUDO_INIT__
# }
#
# void M1Env::GraphInit::dbg_dump_pseudo_constants(){
#     qCDebug(g_cat_silence) << QString("================ Constants dump ========");
#
#     __PSEUDO_DUMP__
# }
#
# void M1Env::GraphInit::init_base(){
#     __INIT_BASE__
# }
#
# void M1Env::GraphInit::init_plato(){
#     __INIT_PLATO__
# }
# """
