// The enclosure's 3D viewer on the Build & order page: the part buttons swap
// the model <model-viewer> shows (self-hosted, assets/javascripts/vendor/
// model-viewer.min.js, copied in by web/scripts/vendor-model-viewer.mjs).
(function () {
  var reduceMotion = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  document.querySelectorAll('.sqm-model').forEach(function (box) {
    var viewer = box.querySelector('model-viewer');
    if (!viewer) return;
    // Spinning on its own is decoration: not for people who ask for less motion.
    if (reduceMotion) viewer.removeAttribute('auto-rotate');

    var buttons = box.querySelectorAll('button[data-src]');
    buttons.forEach(function (button) {
      button.addEventListener('click', function () {
        viewer.setAttribute('src', button.getAttribute('data-src'));
        viewer.setAttribute('alt', button.getAttribute('data-alt'));
        buttons.forEach(function (other) {
          other.setAttribute('aria-pressed', other === button ? 'true' : 'false');
        });
      });
    });
  });
})();
