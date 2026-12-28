# Two Solar Powered Community Health Clinics: Project Schedule

**ESMA 362 Systems Project Management · Khalifa University, Fall 2026**

| Member | Part |
|---|---|
| Mohina Rustamova | Microsoft Project files: schedules, resources, costs, levelling and scenarios |
| Ghadeer Almazrouei, Jowaireyah Al Ali | Planning report |

Horizon Infrastructure Ltd., the company in our course brief, has to design and build two small clinics while sharing workers, equipment and specialists between them. We planned the work in Microsoft Project, compared scheduling strategies, and recommended the one with the best balance of time and cost.

## Result

We recommend the **mixed strategy (S2)**: both clinics in **107 working days** for **$169,840**, from 2 November 2026 to 14 April 2027.

| Scenario | Finish | Working days | Cost | Extra cost per day saved vs S2 |
|---|---|---|---|---|
| S1 Parallel | 25 Mar 2027 | 93 | $196,040 | $1,871 |
| **S2 Mixed (recommended)** | 14 Apr 2027 | 107 | $169,840 | baseline |
| S3 Targeted | 12 Apr 2027 | 105 | $176,590 | $3,375 |

Building the clinics one after the other would take 186 working days.

## Main findings

- **Shared specialists cause the delays, not the trades.** Every resource clash came from roles or machines that exist as a single unit, such as the Architect/Designer, Civil Engineer and Concrete Mixer.
- **There is no single bottleneck.** A second concrete mixer or more procurement capacity saved no time. Expanding the design team (S3) saved only 2 of the 14 days.
- **Clinic B sets the finish date.** The critical path runs through Clinic B, whose design has to wait for the shared design team.
- **Foundation and structural work is the largest cost:** $74,680, about 44% of the total.

## Method

1. Build the Clinic A schedule with its tasks, dependencies, calendar, resources and costs.
2. Combine both clinics in one master plan and find the overallocated resources.
3. Level the resources, with priority 500 for Clinic A and 400 for Clinic B, and no task splitting.
4. Compare the scenarios on duration and cost.

## Files

| File | What it is |
|---|---|
| `ms-project/ClinicA_final.mpp` | Clinic A on its own: 93 days, $84,920 |
| `ms-project/ClinicMaster_v2.mpp` | both clinics combined, before resource levelling |
| `ms-project/ClinicMaster_S1_Parallel.mpp` | scenario 1: both clinics at once, with duplicated single-unit resources |
| `ms-project/ClinicMaster_S2_Mixed.mpp` | scenario 2: shared resources, levelled |
| `ms-project/ClinicMaster_S3_Targeted.mpp` | scenario 3: S2 with an expanded design team |
| `ms-project/ClinicMaster_FINAL.mpp` | final master plan, based on S2 |
| [`reports/planning_report.pdf`](reports/planning_report.pdf) | full report with assumptions, costs and critical path |
| [`reports/Gantt_Chart.pdf`](reports/Gantt_Chart.pdf) | Gantt chart of the final plan |
| [`reports/Network_Diagram.pdf`](reports/Network_Diagram.pdf) | network diagram of the final plan |

The `.mpp` files open in Microsoft Project.

## Limitations

- Resource rates come from the course brief, and the crew sizes, holidays and weather days are our assumptions.
- Structural inspection (activity 3.5) has no successor in the brief, so the schedule does not hold later work for it.

[Back to all courses](../README.md)
