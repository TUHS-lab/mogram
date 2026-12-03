import { useState } from 'react';

const messages = Array.from({ length: 24 }, (_, i) => `Панель для эскиза анимации ${i + 1}`);

export default function MotionLab() {
  const [scroll, setScroll] = useState(0);
  const progress = Math.min(scroll / 140, 1);
  const headerHeight = 74 + progress * 78;

  return (
    <main className="motion-lab" onScroll={(event) => setScroll(event.currentTarget.scrollTop)}>
      <style>{`
        * { box-sizing: border-box; }
        body { margin: 0; background: #101419; color: #f2f5f8; font: 14px/1.4 Inter, system-ui, sans-serif; }
        .motion-lab { width: min(620px, 100vw); height: 100vh; margin: auto; overflow: auto; background: #171c22; scrollbar-width: thin; }
        .motion-header { position: sticky; top: 0; z-index: 2; overflow: hidden; background: rgba(27, 34, 42, .96); border-bottom: 1px solid rgba(255,255,255,.08); transition: height 90ms linear; }
        .motion-title { height: 58px; display: flex; align-items: center; gap: 12px; padding: 0 18px; font-weight: 650; }
        .avatar { width: 36px; height: 36px; border-radius: 50%; background: linear-gradient(140deg,#76b5e5,#45536b); }
        .absorbed { height: 40px; display: flex; align-items: center; gap: 8px; padding: 0 18px 9px 66px; white-space: nowrap; opacity: var(--opacity); transform: translateY(var(--lift)); transition: opacity 140ms ease, transform 220ms cubic-bezier(.2,.8,.2,1); }
        .chip { border-radius: 999px; padding: 6px 11px; background: #28323e; color: #aebdcc; }
        .motion-content { padding: 14px; }
        .card { min-height: 96px; margin-bottom: 9px; padding: 18px; border-radius: 20px; background: #222a33; color: #c1cbd4; }
        .composer { position: sticky; bottom: 10px; display: flex; align-items: center; gap: 10px; margin: 0 14px 10px; padding: 8px 10px; border-radius: 28px; background: #202a36; box-shadow: 0 8px 22px #0006; }
        .composer input { min-width: 0; flex: 1; border: 0; outline: 0; color: white; background: transparent; padding: 8px 12px; }
        .round { width: 36px; height: 36px; border-radius: 50%; background: #2a3542; color: #9ecdf4; }
      `}</style>
      <header className="motion-header" style={{ height: headerHeight }}>
        <div className="motion-title"><span>‹</span><span className="avatar" /><span>Kierra Dev · в сети</span></div>
        <div className="absorbed" style={{ '--opacity': 0.25 + progress * 0.75, '--lift': `${(1 - progress) * 8}px` }}>
          <span className="chip">Информация</span><span className="chip">Медиа</span><span className="chip">Подарки</span>
        </div>
      </header>
      <section className="motion-content">
        {messages.map((message, i) => <article className="card" key={message}>{message}<br /><small>Прокрути список, чтобы увидеть переход шапки</small></article>)}
      </section>
      <div className="composer"><button className="round">＋</button><input placeholder="Сообщение…" /><button className="round">☺</button></div>
    </main>
  );
}
