/* ============================================================
   SNAKE ARENA — 交互脚本
   导航状态 / 滚动入场 / 数字滚动 / 截图灯箱
   ============================================================ */
(function () {
  'use strict';

  /* ---------- 1. 导航栏滚动状态 ---------- */
  var nav = document.getElementById('nav');
  function onScroll() {
    if (window.scrollY > 24) nav.classList.add('scrolled');
    else nav.classList.remove('scrolled');
  }
  onScroll();
  window.addEventListener('scroll', onScroll, { passive: true });

  /* ---------- 2. 滚动入场动画 ----------
     安全策略：内容默认可见，只有在确认观察器可用的前提下才隐藏。
     这样即使 JS 失败或观察器不触发，页面也永远不会变成一片空白。 */
  var reveals = Array.prototype.slice.call(document.querySelectorAll('.reveal'));
  var reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  function showAll() {
    reveals.forEach(function (el, i) {
      el.style.transitionDelay = '';
      el.classList.add('in');
    });
  }

  if (!('IntersectionObserver' in window) || reduceMotion) {
    showAll();
  } else {
    // 先挂载动画初始态，再观察
    document.documentElement.classList.add('js-reveal');

    var io = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (!entry.isIntersecting) return;
        var el = entry.target;
        el.style.transitionDelay = (parseInt(el.dataset.delay || '0', 10)) + 'ms';
        el.classList.add('in');
        io.unobserve(el);
      });
    }, { rootMargin: '0px 0px -40px 0px', threshold: 0 });

    // 按 DOM 顺序给同批元素分配错峰延迟
    var counter = 0;
    reveals.forEach(function (el, i) {
      var prev = reveals[i - 1];
      if (prev && prev.parentNode === el.parentNode) counter++;
      else counter = 0;
      el.dataset.delay = String((counter % 6) * 70);
      io.observe(el);
    });

    // 兜底：布局稳定后再扫一遍，把已在视口内的元素直接显示
    window.addEventListener('load', function () {
      reveals.forEach(function (el) {
        var r = el.getBoundingClientRect();
        if (r.top < window.innerHeight && r.bottom > 0) el.classList.add('in');
      });
    });

    // 最终兜底：1.2 秒后无论如何都让内容可见
    setTimeout(showAll, 1200);
  }

  /* ---------- 3. 数字滚动 ---------- */
  var nums = Array.prototype.slice.call(document.querySelectorAll('.stat b'));
  var NUM_RE = /^([\d.]+)(.*)$/;

  // 先把目标值记下来，避免重复触发时读到动画中间值
  var numTargets = nums.map(function (el) {
    var m = el.textContent.trim().match(NUM_RE);
    return m ? { text: m[1], suffix: m[2] || '', value: parseFloat(m[1]) } : null;
  });

  function countUp(el, info) {
    var target = info.value;
    var decimals = (info.text.split('.')[1] || '').length;
    var finalText = info.text + info.suffix;
    if (!isFinite(target) || target === 0 || target > 100000) return;

    // 动画未跑完（切后台、丢帧）也必须落在正确值上
    var done = false;
    function settle() {
      if (done) return;
      done = true;
      el.textContent = finalText;
    }

    var dur = 900;
    var start = null;

    function frame(ts) {
      if (done) return;
      if (start === null) start = ts;
      var p = Math.min((ts - start) / dur, 1);
      var eased = 1 - Math.pow(1 - p, 3);
      el.textContent = (target * eased).toFixed(decimals) + info.suffix;
      if (p < 1) requestAnimationFrame(frame);
      else settle();
    }

    requestAnimationFrame(frame);
    // 兜底：无论动画是否被中断，2 秒后强制写入最终值
    setTimeout(settle, 2000);
  }

  if ('IntersectionObserver' in window && !reduceMotion && window.requestAnimationFrame) {
    var numIo = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (!entry.isIntersecting) return;
        var idx = nums.indexOf(entry.target);
        if (idx !== -1 && numTargets[idx]) countUp(entry.target, numTargets[idx]);
        numIo.unobserve(entry.target);
      });
    }, { threshold: 0.4 });
    nums.forEach(function (el) { numIo.observe(el); });
  }

  /* ---------- 4. 截图灯箱 ---------- */
  var lb     = document.getElementById('lightbox');
  var lbImg  = document.getElementById('lbImg');
  var lbCap  = document.getElementById('lbCap');
  var lbX    = document.getElementById('lbClose');
  var lastFocus = null;

  function openBox(src, cap) {
    lastFocus = document.activeElement;
    lbImg.src = src;
    lbImg.alt = cap || '放大截图';
    lbCap.textContent = cap || '';
    lbCap.style.display = cap ? '' : 'none';
    lb.classList.add('open');
    document.body.style.overflow = 'hidden';
    lbX.focus();
  }

  function closeBox() {
    lb.classList.remove('open');
    lbImg.removeAttribute('src');
    document.body.style.overflow = '';
    if (lastFocus && lastFocus.focus) lastFocus.focus();
  }

  Array.prototype.forEach.call(
    document.querySelectorAll('[data-lb]'),
    function (el) {
      el.addEventListener('click', function () {
        openBox(el.dataset.lb, el.dataset.cap);
      });
      el.setAttribute('tabindex', '0');
      el.setAttribute('role', 'button');
      el.addEventListener('keydown', function (e) {
        if (e.key === 'Enter' || e.key === ' ') {
          e.preventDefault();
          openBox(el.dataset.lb, el.dataset.cap);
        }
      });
    }
  );

  lbX.addEventListener('click', closeBox);
  lb.addEventListener('click', function (e) {
    if (e.target === lb || e.target.parentNode === lb && e.target.tagName !== 'IMG') closeBox();
  });
  document.addEventListener('keydown', function (e) {
    if (e.key === 'Escape' && lb.classList.contains('open')) closeBox();
  });

  /* ---------- 5. 导航锚点平滑滚动兜底 ---------- */
  Array.prototype.forEach.call(
    document.querySelectorAll('a[href^="#"]'),
    function (a) {
      a.addEventListener('click', function (e) {
        var id = a.getAttribute('href');
        if (id === '#' || id.length < 2) return;
        var target = document.querySelector(id);
        if (!target) return;
        e.preventDefault();
        target.scrollIntoView({ behavior: 'smooth', block: 'start' });
        history.replaceState(null, '', id);
      });
    }
  );

  /* ---------- 6. 控制台签名 ---------- */
  console.log(
    '%c SNAKE ARENA %c 网站已就绪 ',
    'background:#4ade80;color:#04140a;font-weight:700;padding:3px 8px;border-radius:4px 0 0 4px',
    'background:#12162a;color:#97a3c4;padding:3px 8px;border-radius:0 4px 4px 0'
  );
})();
