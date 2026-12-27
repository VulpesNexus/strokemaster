# StrokeMaster documentation

- [What to know](WHAT_TO_KNOW.md): what each plugin does to documents, and its limits
- [What each switch fixes](FEATURES.md): one example per switch, off and on
- [Using StrokeMaster](USING_STROKEMASTER.md): workflow, installation, and the InDesign scripts
- [Release notes for 1.2.3](RELEASE_1.2.3.md): Illustrator
- [Release notes for 1.2.2](RELEASE_1.2.2.md): Illustrator
- [Release notes for 1.2.1](RELEASE_1.2.1.md): InDesign
- [Release notes for 1.2.0](RELEASE_1.2.0.md): Illustrator and InDesign
- [Technical background and verification](TECHNICAL_BACKGROUND.md): how the plugins draw, how they are built, and what was tested
- [Plugin identity and distribution](PLUGIN_DISTRIBUTION.md): the unassigned InDesign prefix and what it means
- [Open engineering questions](OPEN_QUESTIONS.md): what is not settled

## Research and certification records

Working records, kept as evidence. Each describes the build and the day it was written for, not the current release: a limit named there may be gone, and a plan may have been dropped. Begin with the pages above.

### InDesign: how the plugin was certified

- [Route W certification, 2026-09-25](ROUTE_W_CERTIFICATION_2026-09-25.md)
- [Cross-frame stroke order, 2026-09-26](CROSS_FRAME_RESEARCH_2026-09-26.md)
- [Route X on InDesign 21.6, 2026-10-03](ROUTE_X_21_6_RECERTIFICATION_2026-10-03.md)
- [Coverage census, 2026-10-04](COVERAGE_CENSUS_2026-10-04.md)
- [Release-candidate checks, 2026-10-05](RELEASE_CANDIDATE_CHECKS_2026-10-05.md)
- [Release-candidate checks, 2026-10-06](RELEASE_CANDIDATE_CHECKS_2026-10-06.md)
- [Screen refresh, 2026-11-01](INDESIGN_SCREEN_REFRESH_2026-11-01.md)
- [Small enclosed holes, 2026-11-02](INDESIGN_SMALL_HOLES_2026-11-02.md)
- [Gap and panel follow-up, 2026-11-02](2026-11-02_FOLLOWUP.md)
- [Route X on InDesign 2027, 2026-12-12](ROUTE_X_INDESIGN_22_2026-12-12.md)
- [Route X 1.2.2 on InDesign 2026 and 2027, 2026-12-25](ROUTE_X_1.2.2_2026-12-25.md): a build that was not released

### InDesign: how it draws strokes

- [Stroke investigation](INDESIGN_STROKE_INVESTIGATION.md)
- [SDK map](INDESIGN_STROKE_SDK_MAP.md)
- [Paint interception audit](INDESIGN_PAINT_INTERCEPTION_AUDIT.md)
- [Unstroked victim: root cause](UNSTROKED_VICTIM_ROOT_CAUSE.md)
- [A utility for mirrored text frames](LINKED_TEXT_UTILITY.md)

### Illustrator

- [SDK architecture audit](ILLUSTRATOR_ARCHITECTURE_AUDIT.md)
- [Native load experiments](ILLUSTRATOR_NATIVE_LOAD_REPORT.md)
- [Portability and InDesign-specific gaps, 2026-10-14](ILLUSTRATOR_PORTABILITY_2026-10-14.md)
- [The native route, 2026-10-15](ILLUSTRATOR_NATIVE_ROUTE_2026-10-15.md)
- [The native route's gaps, 2026-10-16](ILLUSTRATOR_NATIVE_GAPS_2026-10-16.md)
- [Stroke alignment, 2026-10-16](STROKE_ALIGNMENT_AVAILABILITY_2026-10-16.md)
- [Native story fill, 2026-10-29](ILLUSTRATOR_NATIVE_STORY_2026-10-29.md)
- [Text parity, 2026-10-29](ILLUSTRATOR_TEXT_PARITY_2026-10-29.md)
- [Text route, 2026-10-30](ILLUSTRATOR_TEXT_ROUTE_2026-10-30.md)
- [The panel, 2026-10-30](ILLUSTRATOR_PANEL_2026-10-30.md)
- [Hand tests, 2026-10-30](ILLUSTRATOR_HAND_TESTS_2026-10-30.md)
- [Certification of 1.2.2, 2026-12-25](ILLUSTRATOR_CERTIFICATION_1.2.2_2026-12-25.md): a build that was not released, what its successors correct, and the released build
- [Certification of 1.2.3, 2026-12-27](ILLUSTRATOR_CERTIFICATION_1.2.3_2026-12-27.md): the alignment commands, and a comparison of everything else with 1.2.2

### Geometry of joins and outlines

- [Stroke mechanisms](STROKE_MECHANISMS.md)
- [Where the miter spike comes from](MITER_JOIN_HISTORY.md)
- [Local miter geometry contract](MITER_GEOMETRY_CONTRACT.md)
- [Miter experiment, 2026-09-30](MITER_RESUME_2026-09-30.md)
- [Filled-region outward offset](REGION_OFFSET_EXPERIMENT.md)
- [Topology-aware regions](TOPOLOGY_GEOMETRY_DESIGN.md)

### Censuses, audits, and reviews

- [Research revival, 2026-09-25](STROKEMASTER_RESEARCH_REVIVAL_2026-09-25.md)
- [Takeover audit](PROJECT_TAKEOVER_AUDIT.md)
- [Host support matrix](HOST_SUPPORT_MATRIX.md)
- [Stroke defect and limitation census](STROKE_DEFECT_AND_LIMITATION_CENSUS.md)
- [Stroke fixture census](STROKE_FIXTURE_CENSUS.md)
- [Review of 2026-11-01](REVIEW_2026-11-01.md)
- [Review of 2026-11-02](REVIEW_2026-11-02.md)
- [Documents that moved into this folder](RELOCATIONS.md)
