# Simulation notice

**All CSV and log data in this directory are illustrative simulation output, not measurements collected by a physical gateway.**

There are 1,000 attempted transmissions per payload size and strategy. Lost attempts are recorded in each strategy's `csv/<strategy>/simulation_schedule.csv`; packet CSVs and logs contain received packets only. The simulated channels are 433.175, 433.375, and 433.575 MHz.

The comparison table is used as a nominal reference, with packet losses, hopping decisions, RSSI, and SNR varied by the generator's fixed seed. In this illustrative run, TinyML SNR is additionally reduced by 4.0 dB at 30 B, 3.0 dB at 74 B, and 3.5 dB at 118 B. These are modeling adjustments, not measured corrections or a validated radio-propagation model. Numeric payload bodies in logs are placeholders.

The reproducible generator is `TinyML/scripts/regenerate_gateway_illustrative_data.py`.
