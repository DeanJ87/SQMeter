// The enclosure's 3D viewer on the Build & order page: the part buttons swap
// the model <model-viewer> shows (self-hosted, assets/javascripts/vendor/
// model-viewer.min.js, copied in by web/scripts/vendor-model-viewer.mjs).
// The model files are a fixed list here; they live in docs/hardware/models/.
(function () {
  var MODELS = {
    box: 'enclosure-box-tht.glb',
    lid: 'enclosure-lid-2lens-tht.glb',
    louvre: 'enclosure-louvre.glb',
    base: 'enclosure-base.glb',
  };
  // This script is assets/javascripts/enclosure-viewer.js, so the site root is
  // two folders up wherever the site is hosted.
  var folder = new URL('../../hardware/models/', document.currentScript.src);
  var reduceMotion = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  document.querySelectorAll('.sqm-model').forEach(function (box) {
    var viewer = box.querySelector('model-viewer');
    if (!viewer) return;
    // Spinning on its own is decoration: not for people who ask for less motion.
    if (reduceMotion) viewer.removeAttribute('auto-rotate');

    var buttons = box.querySelectorAll('button[data-part]');
    buttons.forEach(function (button) {
      var file = MODELS[button.getAttribute('data-part')];
      if (!file) return;
      button.addEventListener('click', function () {
        viewer.src = new URL(file, folder).href;
        viewer.alt = button.getAttribute('data-alt');
        buttons.forEach(function (other) {
          other.setAttribute('aria-pressed', other === button ? 'true' : 'false');
        });
      });
    });
  });
})();
