<!--
    =====================================
    generator=datazen
    version=3.2.3
    hash=ce54a6e488b68c8a67a91575924b5cca
    =====================================
-->

# wigwam ([0.1.0](https://github.com/libre-embedded/wigwam/releases/tag/0.1.0))

[![codecov](https://codecov.io/gh/libre-embedded/wigwam/branch/main/graph/badge.svg)](https://codecov.io/gh/libre-embedded/wigwam)
![Build Status](https://github.com/libre-embedded/wigwam/actions/workflows/yambs-project.yml/badge.svg)

*The supreme art of war is to subdue the enemy without fighting.*

## Documentation

### Generated

* By [sphinx+breathe+exhale](https://vkottler.github.io/cpp/sphinx/wigwam/)
(What's [sphinx](https://www.sphinx-doc.org/en/master/) /
[breathe](https://breathe.readthedocs.io/en/latest/) /
[exhale](https://exhale.readthedocs.io/en/latest/)?)

## Workflow

Install [vmklib](https://github.com/libre-embedded/vmklib) such that you can
`mk --version` (a `pip install vmklib` to your desired Python environment is
all that's needed).

From a fresh checkout:

```
git submodule update --init
mk dz-sync
mk g
```

This should result in fully compiled code that you can now use or add to.


### Generating Interfaces

Structs and enumerations can be defined for
[ifgen](https://github.com/libre-embedded/ifgen) which can then generate C++ source
code into the project.

Generating configurations based on an
[SVD](https://github.com/libre-embedded/ifgen/tree/master/ifgen/data/svd) file:

```
mk ifgen-svd-XMC4700
```

Generating code from an `ifgen.yaml` in the root directory of the project:

```
mk ifgen
```
