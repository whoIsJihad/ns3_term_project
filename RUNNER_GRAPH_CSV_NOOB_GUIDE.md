
## 8) Remote execution: should you do it?

If your local machine is too slow, yes, remote is a good idea.

Simple remote workflow:
1. Push code to git (or copy with rsync).
2. Run sweep on remote Linux VM/server.
3. Download only result folder (all_results.csv, plots, report).

You do not need GUI remotely.

---

## Appendix: Minimal tab-indented loops (plain pseudocode)

Here are the exact simple loops (tabs used for indentation) that show how the runner iterates over parameters and algorithms.

```
wired_algorithms = [ ... ]
wireless_algorithms = [ ... ]
nodes = [ ... ]
flows = [ ... ]
rates = [ ... ]
speeds = [ ... ]

for param in ["nNodes", "nFlows", "packetsPerSecond"]:
	for value in values_for(param):    # nodes / flows / rates
		for algo in wired_algorithms:
			print("run wired", algo, param, value)

for param in ["nNodes", "nFlows", "packetsPerSecond", "nodeSpeed"]:
	for value in values_for(param):    # nodes / flows / rates / speeds
		for algo in wireless_algorithms:
			print("run wireless", algo, param, value)
```

This is exactly the order used to compute the total planned runs (wired cases × wired algos, plus wireless cases × wireless algos).

## 9) Quick sanity checklist before submission

- all_results.csv has mostly Status=ok
- strict_slice_metadata.csv exists
- each final plot corresponds to one fixed baseline
- report explains that wireless can be non-monotonic due to dynamics
- runtime budget justified by 2-phase methodology

---
