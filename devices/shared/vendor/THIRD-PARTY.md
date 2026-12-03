# Third-Party Browser Runtime Assets

The reusable OpenToy Three.js device viewer vendors **Three.js `0.185.1`** (`three@0.185.1` from npm / `https://github.com/mrdoob/three.js/releases/tag/r185`) under the MIT License so exported viewers run offline and on static GitHub Pages with zero runtime CDN requests. See [`THREE-LICENSE.txt`](THREE-LICENSE.txt).

| File | Bytes | SHA-256 | Notes |
| --- | --- | --- | --- |
| `three.core.min.js` | `385386` | `05b2609338c76cd65daf74f3ac515bc9a5045e1b3b33edc07d8c9bd55250fa90` | Unmodified `three@0.185.1` `build/three.core.min.js` |
| `three.module.min.js` | `365552` | `86bcee248b64f44bcfc23c331ae74619061957d59cab040171dcb6fb5900beb6` | Unmodified `three@0.185.1` `build/three.module.min.js` |
| `OrbitControls.js` | `40520` | `845c827054bda45b84ae0e9e0db4e707f75d2182af9cd88787b2cac86aeef8ef` | `three@0.185.1` `examples/jsm/controls/OrbitControls.js` (`faabb4e8dfd9235ee4a9fd7c9a3d75f90f1689dbd4944bd6fd32117dacec5f93`) with bare `'three'` specifier rewritten to `'./three.module.min.js'` for bundler-free offline ES modules |
