"""Illustrative 1992-dollar sensitivity, NOT a die-size estimate or quote.
1993 Microprocessor Report $1300/150 mm 0.8um wafer cost is a near-era anchor.
Purchase factor and all other costs are explicit scenario assumptions.
"""
import csv, math, sys
w = csv.writer(sys.stdout)
w.writerow(["tier","die_mm2","defects_cm2","wafer_cost","gross_dies","die_yield","good_die_cost","package_test","final_yield","purchase_factor","support","recurring_estimate","allowance","delta"])
for tier, sizes, pack, support, budget in [("Lite",(40,60,80),3.5,0,20),("Full",(60,80,100),5.5,2,25)]:
    for a in sizes:
        for d in (.5,1,2):
            for wafer in (1000,1300,1800):
                dies=math.floor(math.pi*75**2/a-math.pi*150/math.sqrt(2*a))
                y=math.exp(-d*a/100)
                cost=wafer/(dies*y)
                total=(cost+pack)/.95*1.25+support
                w.writerow([tier,a,d,wafer,dies,round(y,6),round(cost,2),pack,.95,1.25,support,round(total,2),budget,round(total-budget,2)])
