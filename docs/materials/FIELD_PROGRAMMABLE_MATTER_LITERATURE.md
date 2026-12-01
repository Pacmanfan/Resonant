# Field-Programmable Matter: the reference library

**Status:** current (REQ-CHAT-20261129-005, Prompt 41; RES-FPM-009, RES-FPM-010).
**Knowledge records:** `docs/materials/FIELD_MATERIAL_INTERACTIONS.md`.
**Architecture:** `docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`.

Resonant had no literature registry before this page: citations were inline
author-year text in source comments and free-text `source` strings of material
values (`materials::PropertyValue`, `matter::SourcedValue`), with no DOI
anywhere. This page is the first structured library. It is documentation, not a
database (see "Format and future registry" below).

## How a record was verified

Every record below was checked on 2026-11-30 against the registry the DOI
resolves through, not written from memory:
- the Crossref record of the DOI (`api.crossref.org/works/<DOI>`): title, every
  author, journal, volume, issue, pages or article number, dates, type,
  publisher;
- where Crossref had no record, the DOI handle service (`doi.org`), to see
  whether the DOI exists at all;
- PubMed (NCBI E-utilities) for PubMed ids and for abstracts that Crossref does
  not carry.

The **summary** of a record paraphrases the abstract that Crossref or PubMed
returned. Where neither had an abstract, the record says so and is kept by its
verified title only: such a record is listed for its subject and **supports no
claim on these pages beyond what its title states**. A summary is not a
reading of the full paper; "supports" names the concept the abstract bears on,
not a validation of any Resonant model (no Resonant model of these mechanisms
exists).

Kinds: **review**, **experimental**, **theoretical**, **computational**, or
"not stated" when the record does not say.

## The ten starting references of the request

The request listed ten references to start from, with a warning that their
metadata had to be verified. What each resolves to:

| # | As given | What the registry says | Verdict | Record |
|---|---|---|---|---|
| 1 | Hu, Y., Materials Horizons 2021, DOI 10.1039/D0MH01322F | the same paper, sole author Yingbin Hu, Mater. Horiz. 8(3) 885-911 | verified | L-FAM-1 |
| 2 | "Field assisted additive manufacturing for polymers and metals: materials and methods", *Progress in Additive Manufacturing*, DOI 10.1080/17452759.2023.2256707 | the same title by Al Noman, Kumar and Dickens, published in **Virtual and Physical Prototyping** 18(1) e2256707, 2023 | **mislabelled journal**; the DOI is right | L-FAM-2 |
| 3 | Two-Photon Polymerization review, Advanced Science, DOI 10.1002/advs.202204072 | the same paper, O'Halloran, Pandit, Heise, Kellett, Adv. Sci. 10(7) 2204072, 2023 | verified | L-PHO-1 |
| 4 | Hu et al., Dielectrophoresis review, Electrophoresis 2024, DOI 10.1002/elps.202300299 | the same paper, Hu, Ji, Chen, Tong, Electrophoresis 45(17-18) 1574-1596 | verified | L-ELE-2 |
| 5 | Munaz, Shiddiky, Nguyen, Biomicrofluidics 2018, DOI 10.1063/1.5035388 | the same paper, Biomicrofluidics 12(3) 031501 (Shiddiky's initials are M. J. A.) | verified | L-MAG-1 |
| 6 | "Electromagnetic Forces and Torques: From Dielectrophoresis to Optical Tweezers", Chemical Reviews, DOI 10.1021/acs.chemrev.2c00576 | the same paper, Riccardi and Martin, Chem. Rev. 123(4) 1680-1711, 2023 | verified | L-ELE-3 |
| 7 | "Directed Assembly of Particles for Additive Manufacturing of Particle-Polymer Composites", PMID 34470709 | PMID 34470709 is an unrelated ophthalmology corrigendum (Am. J. Ophthalmol. 231, 210, 2021). The paper is **PMID 34442557**: Shabaniverki and Juárez, Micromachines 12(8) 935, 2021, DOI 10.3390/mi12080935 | **wrong PMID**; corrected | L-FAM-4 |
| 8 | "A review of strengthening mechanisms and applications of the multifield-coupled manufacturing process", J. Mater. Process. Technol. 2023, DOI 10.1016/j.jmatprotec.2023.118128 | the same paper, Zhao, Zhang, Wan, vol. 320, 118128 | verified (no abstract available) | L-MFC-1 |
| 9 | "Review on field assisted metal additive manufacturing", *Journal of Manufacturing Processes*, DOI 10.1016/j.ijmachtools.2023.104032 | the same title by Tan and eleven co-authors, published in **International Journal of Machine Tools and Manufacture** 189, 104032, 2023 | **mislabelled journal**; the DOI is right | L-FAM-3 |
| 10 | "Shaping Matter with Acoustic Waves: From Particles to Functional Structures", a 2026 review, no DOI | an exact title match: Kenigsberg, Zlotnikov, Fiorentino, Elias, Nagler-Avramovitz, Shpaisman, Advanced Functional Materials 36(58) e76673, online 2026-06-29, DOI 10.1002/adfm.76673 | found and verified | L-ACO-8 |

---

## Collection: field-assisted manufacturing (L-FAM)

**L-FAM-1.** Hu, Yingbin. "Recent progress in field-assisted additive
manufacturing: materials, methodologies, and applications." *Materials
Horizons* 8(3), 885-911 (2021; online 2020-12-16). DOI
[10.1039/D0MH01322F](https://doi.org/10.1039/d0mh01322f). PMID 34821320.
Kind: review.
Summary: reviews magnetic-, electric- and acoustic-field-assisted additive
manufacturing and 4D printing (materials, methods, applications) as answers to
limited materials, anisotropy, low speed and coarse resolution of conventional
printing, with challenges and trends.
Supports: the field taxonomy (acoustic, electric, magnetic families) and the
field-assisted process family of the architecture.

**L-FAM-2.** Al Noman, Abdullah; Kumar, Balaji Krishna; Dickens, Tarik. "Field
assisted additive manufacturing for polymers and metals: materials and
methods." *Virtual and Physical Prototyping* 18(1), e2256707 (2023; online
2023-10-10). DOI
[10.1080/17452759.2023.2256707](https://doi.org/10.1080/17452759.2023.2256707).
Kind: not stated in the record. No abstract available (Crossref, PubMed):
recorded by title. The request named the journal as Progress in Additive
Manufacturing; the DOI resolves to Virtual and Physical Prototyping.

**L-FAM-3.** Tan, Chaolin; Li, Runsheng; Su, Jinlong; Du, Dafan; Du, Yang;
Attard, Bonnie; Chew, Youxiang; Zhang, Haiou; Lavernia, Enrique J.; Fautrelle,
Yves; Teng, Jie; Dong, Anping. "Review on field assisted metal additive
manufacturing." *International Journal of Machine Tools and Manufacture* 189,
104032 (2023). DOI
[10.1016/j.ijmachtools.2023.104032](https://doi.org/10.1016/j.ijmachtools.2023.104032).
Kind: review (per its title). No abstract available: recorded by title. The
request named the journal as Journal of Manufacturing Processes; the DOI
resolves to the International Journal of Machine Tools and Manufacture.

**L-FAM-4.** Shabaniverki, Soheila; Juárez, Jaime J. "Directed Assembly of
Particles for Additive Manufacturing of Particle-Polymer Composites."
*Micromachines* 12(8), 935 (2021; online 2021-08-07). DOI
[10.3390/mi12080935](https://doi.org/10.3390/mi12080935). PMID 34442557.
Kind: review.
Summary: reviews the alignment of particles in polymer inks by electric,
magnetic and acoustic fields during additive manufacturing, and how the
particle distribution affects the composite's properties.
Supports: the operations positioning and orientation (O2, O3) as distinct from
consolidation, and the multi-field process family. (The request's PMID
34470709 is another paper; see the table above.)

## Collection: multi-field coupling (L-MFC)

**L-MFC-1.** Zhao, Rui; Zhang, Dongxu; Wan, Min. "A review of strengthening
mechanisms and applications of the multifield-coupled manufacturing process."
*Journal of Materials Processing Technology* 320, 118128 (2023). DOI
[10.1016/j.jmatprotec.2023.118128](https://doi.org/10.1016/j.jmatprotec.2023.118128).
Kind: review (per its title). No abstract available: recorded by title.

Also in this collection by subject: L-FAM-1, L-FAM-4, L-ACO-7, L-ACO-8,
L-MAG-2, L-MAG-3.

## Collection: acoustic manipulation (L-ACO)

**L-ACO-1.** Bruus, Henrik. "Acoustofluidics 7: The acoustic radiation force
on small particles." *Lab on a Chip* 12(6), 1014-1021 (2012). DOI
[10.1039/c2lc21068a](https://doi.org/10.1039/c2lc21068a). PMID 22349937.
Kind: theoretical (tutorial).
Summary: part 7 of a tutorial series; the theory of the acoustic radiation
force, the second-order time-averaged effect that drives the acoustophoresis of
micrometre-sized particles.
Supports: record A1 (the Gor'kov potential, the contrast factor, the 1D
standing-wave force) and the scaling argument of A2.

**L-ACO-2.** Settnes, Mikkel; Bruus, Henrik. "Forces acting on a small
particle in an acoustical field in a viscous fluid." *Physical Review E* 85(1),
016327 (2012). DOI
[10.1103/PhysRevE.85.016327](https://doi.org/10.1103/PhysRevE.85.016327).
PMID 22400677. Kind: theoretical.
Summary: an analytical radiation force on a compressible sphere in a viscous
fluid from boundary-layer theory, valid for any particle size and boundary-layer
thickness much smaller than the wavelength.
Supports: the viscous correction and the validity limits of A1.

**L-ACO-3.** Friend, James; Yeo, Leslie Y. "Microscale acoustofluidics:
Microfluidics driven via acoustics and ultrasonics." *Reviews of Modern
Physics* 83(2), 647-704 (2011). DOI
[10.1103/RevModPhys.83.647](https://doi.org/10.1103/RevModPhys.83.647).
Kind: review (per its journal). No abstract available: recorded by title.

**L-ACO-4.** Ozcelik, Adem; Rufo, Joseph; Guo, Feng; Gu, Yuyang; Li, Peng;
Lata, James; Huang, Tony Jun. "Acoustic tweezers for the life sciences."
*Nature Methods* 15(12), 1021-1028 (2018). DOI
[10.1038/s41592-018-0222-9](https://doi.org/10.1038/s41592-018-0222-9).
PMID 30478321. Kind: review.
Summary: the history, fundamentals and recent advances of acoustic tweezers for
trapping, rotating, separating and patterning bioparticles from nanometre
vesicles to millimetre organisms.
Supports: A1, A3 (the range of acoustic manipulation operations).

**L-ACO-5.** Marzo, Asier; Seah, Sue Ann; Drinkwater, Bruce W.; Sahoo, Deepak
Ranjan; Long, Benjamin; Subramanian, Sriram. "Holographic acoustic elements for
manipulation of levitated objects." *Nature Communications* 6, 8661 (2015).
DOI [10.1038/ncomms9661](https://doi.org/10.1038/ncomms9661).
Kind: experimental and computational.
Summary: optimizing the phases of a single-sided ultrasonic phased array
translates and rotates levitated particles; the "holographic acoustic elements"
framework produces tweezer, twister and bottle traps.
Supports: A3, acoustic field synthesis and inverse design from a phased array.

**L-ACO-6.** Melde, Kai; Mark, Andrew G.; Qiu, Tian; Fischer, Peer. "Holograms
for acoustics." *Nature* 537(7621), 518-522 (2016). DOI
[10.1038/nature19755](https://doi.org/10.1038/nature19755). PMID 27652563.
Kind: experimental.
Summary: monolithic, rapidly fabricated acoustic holograms reconstruct
arbitrary diffraction-limited ultrasound fields with about a hundred times more
degrees of freedom than phased arrays; used to manipulate solids in water and
liquids and solids in air.
Supports: A3 (field synthesis by a passive phase plate).

**L-ACO-7.** Melde, Kai; Kremer, Heiner; Shi, Minghui; Seneca, Senne; Frey,
Christoph; Platzman, Ilia; Degel, Christian; Schmitt, Daniel; Schölkopf,
Bernhard; Fischer, Peer. "Compact holographic sound fields enable rapid
one-step assembly of matter in 3D." *Science Advances* 9(6), eadf6182 (2023).
DOI [10.1126/sciadv.adf6182](https://doi.org/10.1126/sciadv.adf6182).
Kind: experimental.
Summary: combined 3D holographic ultrasound fields assemble microparticles,
hydrogel beads and cells in one step without contact in standard labware; the
assembly is fixed by gelling the medium, without opposing waves or scaffolds.
Supports: A3, A4 and VME-1 (an acoustic arrangement made permanent by a
separate consolidation mechanism).

**L-ACO-8.** Kenigsberg, Avraham; Zlotnikov, Shelly; Fiorentino, Maya; Elias,
Yuval; Nagler-Avramovitz, Ornit; Shpaisman, Hagay. "Shaping Matter with
Acoustic Waves: From Particles to Functional Structures." *Advanced Functional
Materials* 36(58), e76673 (2026; online 2026-06-29). DOI
[10.1002/adfm.76673](https://doi.org/10.1002/adfm.76673). Kind: review.
Summary: a review of acoustically directed assembly of polymers, inorganic
particles, metals and cells, organised around how sound-made patterns are made
permanent; it separates the arrangement of pre-existing particles from
structures generated during manipulation and covers integration with extrusion
and vat printing.
Supports: the distinction between temporary arrangement and consolidation
(RES-FPM-002, RES-FPM-005), A4 and VME-1.

**L-ACO-9.** Llewellyn-Jones, Thomas M.; Drinkwater, Bruce W.; Trask, Richard
S. "3D printed components with ultrasonically arranged microscale structure."
*Smart Materials and Structures* 25(2), 02LT01 (2016). DOI
[10.1088/0964-1726/25/2/02LT01](https://doi.org/10.1088/0964-1726/25/2/02LT01).
Kind: not stated in the record. No abstract available: recorded by title.

**L-ACO-10.** Greenhall, John; Raeymaekers, Bart. "3D Printing Macroscale
Engineered Materials Using Ultrasound Directed Self-Assembly and
Stereolithography." *Advanced Materials Technologies* 2(9), 1700122 (2017).
DOI [10.1002/admt.201700122](https://doi.org/10.1002/admt.201700122).
Kind: experimental.
Summary: stereolithography layer by layer with an ultrasound field arranging a
chosen particle pattern in each layer, demonstrated with Bouligand laminates
and embedded nickel-coated carbon fibres.
Supports: A4 and VME-1 (acoustic positioning followed by photocuring, layer by
layer).

**L-ACO-11.** Lu, Lu; Tang, Xiaohui; Hu, Shan; Pan, Yayue. "Acoustic
Field-Assisted Particle Patterning for Smart Polymer Composite Fabrication in
Stereolithography." *3D Printing and Additive Manufacturing* 5(2), 151-159
(2018). DOI [10.1089/3dp.2017.0157](https://doi.org/10.1089/3dp.2017.0157).
No abstract available: recorded by title.

**L-ACO-12.** Li, Xinwei; Lim, Kian Meng; Zhai, Wei. "A novel class of
bioinspired composite via ultrasound-assisted directed self-assembly digital
light 3D printing." *Applied Materials Today* 26, 101388 (2022). DOI
[10.1016/j.apmt.2022.101388](https://doi.org/10.1016/j.apmt.2022.101388).
No abstract available: recorded by title.

## Collection: optical manipulation (L-OPT)

**L-OPT-1.** Ashkin, A. "Acceleration and Trapping of Particles by Radiation
Pressure." *Physical Review Letters* 24(4), 156-159 (1970). DOI
[10.1103/PhysRevLett.24.156](https://doi.org/10.1103/PhysRevLett.24.156).
No abstract available: recorded by title.

**L-OPT-2.** Ashkin, A.; Dziedzic, J. M.; Bjorkholm, J. E.; Chu, Steven.
"Observation of a single-beam gradient force optical trap for dielectric
particles." *Optics Letters* 11(5), 288 (1986). DOI
[10.1364/OL.11.000288](https://doi.org/10.1364/OL.11.000288). PMID 19730608.
No abstract available: recorded by title.

Also in this collection by subject: L-ELE-3.

## Collection: photopolymerization (L-PHO)

**L-PHO-1.** O'Halloran, Seán; Pandit, Abhay; Heise, Andreas; Kellett,
Andrew. "Two-Photon Polymerization: Fundamentals, Materials, and Chemical
Modification Strategies." *Advanced Science* 10(7), 2204072 (2023; online
2022-12-30). DOI [10.1002/advs.202204072](https://doi.org/10.1002/advs.202204072).
Kind: review.
Summary: two-photon polymerization from radical and cationic photochemistry to
the main photoresist classes (acrylic, hydrogel, epoxide, hybrid) and their
chemical modification, with applications in tissue scaffolds and micromedical,
optical and drug-delivery devices.
Supports: records C1 and C2 (initiation chemistry, the two-photon route of
NIR curing).

**L-PHO-2.** Ligon, Samuel Clark; Husár, Branislav; Wutzel, Harald; Holman,
Richard; Liska, Robert. "Strategies to Reduce Oxygen Inhibition in
Photoinduced Polymerization." *Chemical Reviews* 114(1), 557-589 (2014; online
2013-10-01). DOI [10.1021/cr3005197](https://doi.org/10.1021/cr3005197).
PMID 24083614. Kind: review (per its journal). No abstract available: recorded
by title.

**L-PHO-3.** Maruo, Shoji; Nakamura, Osamu; Kawata, Satoshi.
"Three-dimensional microfabrication with two-photon-absorbed
photopolymerization." *Optics Letters* 22(2), 132-134 (1997). DOI
[10.1364/OL.22.000132](https://doi.org/10.1364/OL.22.000132). PMID 18183126.
Kind: experimental.
Summary: three-dimensional microfabrication by two-photon photopolymerization
with a 790 nm, 200 fs titanium-sapphire laser, shown on microstructures in a
urethane-acrylate resin.
Supports: C2 (NIR light cures a UV-type resin only through two-photon
absorption at femtosecond peak intensities).

**L-PHO-4.** Kelly, Brett E.; Bhattacharya, Indrasen; Heidari, Hossein;
Shusteff, Maxim; Spadaccini, Christopher M.; Taylor, Hayden K. "Volumetric
additive manufacturing via tomographic reconstruction." *Science* 363(6431),
1075-1079 (2019). DOI
[10.1126/science.aau7114](https://doi.org/10.1126/science.aau7114).
PMID 30705152. Kind: experimental.
Summary: a whole object is printed at once by illuminating a rotating
photosensitive volume with a changing light pattern; 0.3 mm features, printing
around existing objects, print times of 30-120 s.
Supports: C3 (volumetric dose superposition as a curing route).

**L-PHO-5.** Sanders, Samuel N.; Schloemer, Tracy H.; Gangishetty, Mahesh K.;
Anderson, Daniel; Seitz, Michael; Gallegos, Arynn O.; Stokes, R. Christopher;
Congreve, Daniel N. "Triplet fusion upconversion nanocapsules for volumetric 3D
printing." *Nature* 604(7906), 474-478 (2022). DOI
[10.1038/s41586-022-04485-8](https://doi.org/10.1038/s41586-022-04485-8).
PMID 35444324. Kind: experimental.
Summary: silica-encapsulated triplet-fusion upconversion allows volumetric
printing with less than 4 mW of continuous-wave excitation, at power densities
far below those of two-photon printing.
Supports: C3 and table B2 (an upconversion mechanism is what lets NIR light
cure at low intensity).

## Collection: electric-field manipulation (L-ELE)

**L-ELE-1.** Pethig, Ronald. "Review Article - Dielectrophoresis: Status of the
theory, technology, and applications." *Biomicrofluidics* 4(2), 022811 (2010).
DOI [10.1063/1.3456626](https://doi.org/10.1063/1.3456626). Kind: review.
Summary: the theory of dielectrophoresis (including multipole terms and
double-layer effects), electrode technology, patents, and applications
including nanoassembly and cell sorting.
Supports: F2 (the Clausius-Mossotti description and its limits).

**L-ELE-2.** Hu, Sheng; Ji, Junyou; Chen, Xiaoming; Tong, Ruijie.
"Dielectrophoresis: Measurement technologies and auxiliary sensing
applications." *Electrophoresis* 45(17-18), 1574-1596 (2024; online
2024-05-13). DOI [10.1002/elps.202300299](https://doi.org/10.1002/elps.202300299).
Kind: review.
Summary: imaging, fluidic, optical and mechanical methods for measuring
dielectrophoretic forces, and sensors that use dielectrophoresis to trap
targets for label-free detection.
Supports: F2 and the experimental validation framework (how a
dielectrophoretic force is measured rather than assumed).

**L-ELE-3.** Riccardi, Marco; Martin, Olivier J. F. "Electromagnetic Forces
and Torques: From Dielectrophoresis to Optical Tweezers." *Chemical Reviews*
123(4), 1680-1711 (2023). DOI
[10.1021/acs.chemrev.2c00576](https://doi.org/10.1021/acs.chemrev.2c00576).
PMID 36719985. Kind: review (theoretical).
Summary: one framework for the force and torque of an oscillating electric
field on a particle, covering dielectrophoresis at low frequency and optical
tweezers at high frequency; it compares the two and states their hidden
assumptions.
Supports: F2, B1 and the field-material interaction model (one physical
coupling, different regimes and approximations).

**L-ELE-4.** Park, Jang-Ung; Hardy, Matt; Kang, Seong Jun; Barton, Kira;
Adair, Kurt; Mukhopadhyay, Deep kishore; Lee, Chang Young; Strano, Michael S.;
Alleyne, Andrew G.; Georgiadis, John G.; Ferreira, Placid M.; Rogers, John A.
"High-resolution electrohydrodynamic jet printing." *Nature Materials* 6(10),
782-789 (2007). DOI [10.1038/nmat1974](https://doi.org/10.1038/nmat1974).
PMID 17676047. Kind: experimental.
Summary: electrohydrodynamic jet printing through microcapillary nozzles at
sub-micrometre resolution, studied by high-speed imaging; prints polymers,
nanoparticles and nanotubes, and transistors with 1 µm features.
Supports: F3 (electrohydrodynamic deposition).

## Collection: magnetic-field manipulation (L-MAG)

**L-MAG-1.** Munaz, Ahmed; Shiddiky, Muhammad J. A.; Nguyen, Nam-Trung.
"Recent advances and current challenges in magnetophoresis based micro
magnetofluidics." *Biomicrofluidics* 12(3), 031501 (2018). DOI
[10.1063/1.5035388](https://doi.org/10.1063/1.5035388). Kind: review.
Summary: magnetophoresis in microfluidics, stationary versus dynamic fields,
positive versus negative magnetophoresis, and its use in mixing, separation and
trapping, with limitations and outlook.
Supports: G1 (positive and negative magnetophoresis; the field gradient as the
cause of translation).

**L-MAG-2.** Martin, Joshua J.; Fiore, Brad E.; Erb, Randall M. "Designing
bioinspired composite reinforcement architectures via 3D magnetic printing."
*Nature Communications* 6, 8641 (2015). DOI
[10.1038/ncomms9641](https://doi.org/10.1038/ncomms9641). Kind: experimental.
Summary: "3D magnetic printing" combines real-time magnetic colloidal assembly
with additive manufacturing to program the orientation of discontinuous
fibres, reproducing and extending bio-inspired reinforcement architectures.
Supports: G2 (orientation by magnetic torque as an operation distinct from
translation), the acoustic + magnetic and magnetic + optical coordination.

**L-MAG-3.** Kokkinis, Dimitri; Schaffner, Manuel; Studart, André R.
"Multimaterial magnetically assisted 3D printing of composite materials."
*Nature Communications* 6, 8643 (2015). DOI
[10.1038/ncomms9643](https://doi.org/10.1038/ncomms9643). Kind: experimental.
Summary: low magnetic fields orient magnetised platelets in direct-ink-written
inks; with multimaterial dispensing and mixing this controls the local
composition and microstructure.
Supports: G2 (alignment at low field strength by torque).

**L-MAG-4.** de Vicente, Juan; Klingenberg, Daniel J.; Hidalgo-Alvarez, Roque.
"Magnetorheological fluids: a review." *Soft Matter* 7(8), 3701 (2011). DOI
[10.1039/c0sm01221a](https://doi.org/10.1039/c0sm01221a). Kind: review (per its
title). No abstract available: recorded by title.

## Collection: thermal (L-THM)

**L-THM-1.** Piazza, Roberto. "Thermophoresis: moving particles with thermal
gradients." *Soft Matter* 4(9), 1740 (2008). DOI
[10.1039/b805888c](https://doi.org/10.1039/b805888c). No abstract available:
recorded by title. (A DOI 10.1039/b805821a sometimes associated with this
paper does not exist: Crossref and the DOI handle service both return "not
found".)

## Collection: powder compaction and ultrasonic consolidation (L-PWD)

No review of ultrasonic vibration-assisted powder compaction was found in
Crossref; the records below are research articles.

**L-PWD-1.** Abedini, Rezvan; Abdullah, Amir; Alizadeh, Yunes. "Ultrasonic
assisted hot metal powder compaction." *Ultrasonics Sonochemistry* 38, 704-710
(2017; online 2016-09-29). DOI
[10.1016/j.ultsonch.2016.09.025](https://doi.org/10.1016/j.ultsonch.2016.09.025).
PMID 28365216. Kind: experimental.
Summary: power ultrasound applied during hot pressing of AA1100 aluminium
powder gave a higher relative density and better homogeneity, with a larger
effect for finer particles.
Supports: E2 and VME-2 (vibration superimposed on pressure as a densification
aid, measured as density).

**L-PWD-2.** Zhou, Qiang; Song, Shutao; Chen, Quanfang; Bai, Yuanli.
"Comprehensive Studies on Hot Compaction and Vibration-Assisted Compaction
Tests of Aluminum Powder." *Journal of Manufacturing Science and Engineering*
143(1), 011006 (2021; online 2020-10-01). DOI
[10.1115/1.4047998](https://doi.org/10.1115/1.4047998). Kind: experimental and
computational.
Summary: compares cold, hot (300 °C) and vibration-assisted compaction;
vibration barely raised the density but raised the specimens' strength;
Drucker-Prager cap finite-element and analytical models were fitted. (The
abstract does not say the vibration was ultrasonic.)
Supports: E1, E2 and VME-2 (density and strength are separate outcomes; a
continuum compaction model is fitted, not predicted).

**L-PWD-3.** Kong, C. Y.; Soar, R. C.; Dickens, P. M. "Optimum process
parameters for ultrasonic consolidation of 3003 aluminium." *Journal of
Materials Processing Technology* 146(2), 181-187 (2004). DOI
[10.1016/j.jmatprotec.2003.10.016](https://doi.org/10.1016/j.jmatprotec.2003.10.016).
No abstract available: recorded by title.

**L-PWD-4.** Friel, R. J.; Harris, R. A. "Ultrasonic Additive Manufacturing -
A Hybrid Production Process for Novel Functional Products." *Procedia CIRP* 6,
35-40 (2013). DOI [10.1016/j.procir.2013.03.004](https://doi.org/10.1016/j.procir.2013.03.004).
No abstract available: recorded by title.

**L-PWD-5.** Kong, C. Y.; Soar, R. C. "Fabrication of metal-matrix composites
and adaptive composites using ultrasonic consolidation process." *Materials
Science and Engineering A* 412(1-2), 12-18 (2005). DOI
[10.1016/j.msea.2005.08.041](https://doi.org/10.1016/j.msea.2005.08.041).
No abstract available: recorded by title.

## Classical sources not registered

Three classical results used on the knowledge page have no DOI record to check
against, and are therefore **not registered** here: Gor'kov's derivation of the
radiation-force potential (1962, cited through L-ACO-1, which derives it), the
working curve of stereolithography (Jacobs' book) and Heckel's
density-pressure relation for powder compaction (1961). Their bibliographic
details are to be verified against a library catalogue before they are
registered.

## Gaps of the library

- No verified record yet for: electrophoresis and electrodeposition fundamentals,
  electrorheology, induction heating of magnetic particles, laser sintering and
  melting, cure kinetics and cure shrinkage measurement, discrete-element
  modelling of compaction, plasma processing.
- Records without an abstract support nothing beyond their title until they are
  read and summarised.

## Format and future registry

The library is Markdown, one record per entry with fixed fields, so it can be
reviewed and diffed. Nothing reads it. The smallest useful future registry
(recommended, not built; RES-FPM-010): a JSON file of the same records beside
this page, a test that every record has a DOI or an explicit "no DOI" reason
and that every `L-` id cited in `docs/` exists, and a `references` field in the
knowledge records that a material value's `source` can name. It needs no
network access at test time; verification against Crossref stays a recorded,
manual step.
