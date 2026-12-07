# Cold Chain Excursion
An offline C++17 CLI for checking a temperature logger's evidence against a shipment's configured temperature, excursion, and missing-data budgets. It reports **unsupported time separately**: a gap is not proof that the package stayed cold.

## Build and run
```sh
c++ -std=c++17 -O2 -Wall -Wextra -Werror audit.cpp -o cold-audit
./cold-audit fixtures/synthetic.csv 0 600 2 8 90 150 270 150
python3 tests/check.py ./cold-audit
```

The synthetic logger has short hot/cold spans and two unsupported periods. Output includes exact segment bounds, excursion start/end times, cumulative seconds by state, and individual reasons a budget failed. To see a failure, set the excursion budget from 150 to 110.

| Argument | Meaning |
| --- | --- |
| SAMPLES | Strict two-column CSV with header `epoch_s,temp_c`; no quotes; strictly increasing timestamps |
| START, END | Half-open audit window `[START, END)`, Unix epoch seconds |
| MIN_C, MAX_C | Inclusive temperature bounds in decimal degrees Celsius |
| MAX_HOLD_S | Positive maximum seconds a reading may support; no backward interpolation |
| MAX_EXCURSION_S | Maximum any continuous out-of-range run, in seconds |
| MAX_OUTSIDE_S | Maximum cumulative proven-outside duration under the hold model |
| MAX_MISSING_S | Maximum unsupported duration; set to zero to require full coverage |

## Evidence model
A sample supports its recorded value from its timestamp to the earliest of the next sample, the hold limit, or the window end. A preceding sample can support the start of the window if still fresh. Any uncovered portion, including the tail after the last hold limit, is marked missing. A transition directly between high and low remains one out-of-range run; missing time breaks a run, so missing intervals can make true excursions longer than observed. Temperatures exactly at the bounds and durations exactly at the budgets pass.

Exit 0 means all configured budgets passed, 1 means a budget failed, 2 means input was invalid. For machine use, the initial output is CSV with subsequent `#` summary lines. This is an evidence review tool, not a release certification or a physical model of temperature between samples. Choose bounds and hold limits appropriate to your own process.
