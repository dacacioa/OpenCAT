# Dependency and License Notes

## Project license

OpenCAT-authored files use Apache-2.0. This permissive license includes an express patent grant and supports redistribution of source and firmware. ESP-IDF and prospective Espressif components use permissive licenses, but every dependency must be checked at the pinned version before inclusion. Keep third-party notices and licenses when required.

## Initial dependency baseline

| Dependency | Version policy | License review |
|---|---|---|
| ESP-IDF | `v5.5.2` | Review Espressif `COPYING` and bundled component notices at the pinned tag. |
| ESP Web Tools | Pin exact web component version before first deployment | Review upstream package license and transitive dependencies. |
| Python host tooling | Standard library only initially | No runtime third-party packages planned. |

The first firmware currently uses the ESP-IDF USB Host API and has no separately declared managed component. If a CDC-ACM managed component is added, pin its exact version and record its license and transitive dependencies here. Reassess USB Host API migration before ESP-IDF 6.x, where the host stack is distributed separately.
