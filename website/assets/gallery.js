// The box above the gallery: only pictures stay whose name or commands have all the words in it.
(function () {
  var data = document.getElementById('gallery-commands');
  if (!data) return;
  var commands = JSON.parse(data.textContent), box = document.getElementById('gallery-filter');
  var groups = Array.prototype.map.call(document.querySelectorAll('.shots'), function (shots) {
    return { heading: shots.previousElementSibling, shots: shots, links: Array.prototype.slice.call(shots.querySelectorAll('a')) };
  });
  function filter() {
    var words = box.value.toLowerCase().split(/\s+/), left = 0;
    groups.forEach(function (group) {
      var some = false;
      group.links.forEach(function (link) {
        var name = link.querySelector('img').getAttribute('src').replace(/^.*\/|\.webp$/g, '');
        var text = (link.textContent + '\n' + commands[name]).toLowerCase();
        link.hidden = !words.every(function (word) { return text.indexOf(word) >= 0; });
        if (!link.hidden) { some = true; left++; }
      });
      group.heading.hidden = group.shots.hidden = !some;
    });
    document.getElementById('gallery-none').hidden = left > 0;
  }
  box.parentNode.hidden = false;
  box.addEventListener('input', filter);
  filter();                                  // the browser may have kept the words of the last visit
})();
