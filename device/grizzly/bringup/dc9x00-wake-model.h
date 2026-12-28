/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_WAKE_MODEL_H
#define GRIZZLY_DC9X00_WAKE_MODEL_H
#include "dc9x00-continuation-model.h"

/* Pinned with its continuation. Mutations share owner serialization.
 * Actual dispatch, read-side quiescence and later wake are adapter evidence.
 */
struct dc9_wake {
 struct dc9_wake *self;
 struct dc9_owner *owner;
 unsigned long long binding, continuation, epoch, seen;
 unsigned long long publisher, publish_epoch, cover, queued;
 unsigned long long running, run_epoch;
 int delivered, covered, disabled, closing, uncertain, settled;
};
enum dc9_wake_result { DC9_WAKE_NOQUEUE, DC9_WAKE_NEW, DC9_WAKE_COALESCED };
static inline int dc9_wake_valid(const struct dc9_wake *w)
{
 return w && w->self==w && w->owner && dc9_bound(w->owner,w->binding) &&
        w->owner->wake_hold==w->continuation && !w->uncertain && !w->settled;
}
static inline int dc9_wake_init(struct dc9_wake *w, struct dc9_owner *o,
 unsigned long long b,unsigned long long c)
{
 if(!w || w->self || o->wake_hold || !dc9_cont_valid(o,b,c)) return 0;
 w->self=w;w->owner=o;w->binding=b;w->continuation=c;o->wake_hold=c;return 1;
}
static inline int dc9_wake_unknown(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w))return 0;
 w->uncertain=1;dc9_cont_unknown(w->owner,w->binding,w->continuation);return 1;
}
/* Notify for transfer, helper return, child completion, cancellation and close. */
static inline int dc9_wake_notify(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w))return 0;
 if(w->epoch==~0ULL){dc9_wake_unknown(w);return 0;}
 w->epoch++;return 1;
}
/* Composition helpers record the prerequisite transition and its wake
 * demand under the same owner serialization. Raw APIs remain caller-trusting.
 */
static inline int dc9_wake_transfer(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w) || !dc9_cont_transfer(w->owner,w->binding,w->continuation))return 0;
 return dc9_wake_notify(w);
}
static inline int dc9_wake_return(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w) || !dc9_cont_return(w->owner,w->binding,w->continuation))return 0;
 return dc9_wake_notify(w);
}
static inline int dc9_wake_cancel(struct dc9_wake *w,int removed)
{
 if(!dc9_wake_valid(w) || !dc9_cont_cancel(w->owner,w->binding,w->continuation,removed))return 0;
 return dc9_wake_notify(w);
}
static inline unsigned long long dc9_wake_publish(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w) || w->disabled || w->publisher ||
    w->epoch==w->seen || w->owner->serial==~0ULL)return 0;
 w->publisher=++w->owner->serial;w->publish_epoch=w->epoch;
 w->cover=w->queued;w->delivered=w->covered=0;return w->publisher;
}
/* Disposition is evidence beyond a raw queue boolean. False disabled queue
 * does not mean coalesced delivery. Early callback entry is retained.
 */
static inline int dc9_wake_published(struct dc9_wake *w,unsigned long long p,int result)
{
 if(!dc9_wake_valid(w) || !p || p!=w->publisher)return 0;
 if(result==DC9_WAKE_NEW) {
  if(w->queued || (w->cover && !w->covered)){dc9_wake_unknown(w);return 0;}
  if(!w->delivered)w->queued=p;
 } else if(result==DC9_WAKE_COALESCED) {
  if(!w->cover || (w->queued!=w->cover && !w->covered) || w->delivered) {
   dc9_wake_unknown(w);return 0;
  }
 } else if(result==DC9_WAKE_NOQUEUE) {
  if(w->delivered || w->queued || w->running){dc9_wake_unknown(w);return 0;}
  w->disabled=1;
 } else {dc9_wake_unknown(w);return 0;}
 w->publisher=0;w->cover=0;w->delivered=w->covered=0;return 1;
}
static inline unsigned long long dc9_wake_run(struct dc9_wake *w,unsigned long long delivery)
{
 if(!dc9_wake_valid(w) || !delivery || w->running || w->disabled ||
    w->owner->wake_run || w->owner->serial==~0ULL)return 0;
 if(w->queued==delivery)w->queued=0;
 else if(w->publisher==delivery && (!w->cover || w->covered) && !w->delivered)w->delivered=1;
 else return 0;
 if(w->publisher && w->cover==delivery && w->epoch>=w->publish_epoch)w->covered=1;
 w->run_epoch=w->epoch;w->running=++w->owner->serial;
 return w->owner->wake_run=w->running;
}
/* Delivery grants inspection. Typed resume still validates all PM and
 * callback authority. Close always leaves unwind as the only possible action.
 */
static inline int dc9_wake_ready(const struct dc9_wake *w,unsigned long long run)
{
 if(!dc9_wake_valid(w) || !run || w->running!=run)return 0;
 const struct dc9_continuation *c=&w->owner->continuation;
 return dc9_cont_valid(w->owner,w->binding,w->continuation) &&
        c->publication==1 && c->transferred && c->returned && !c->cancel &&
        !w->closing && !w->owner->continuation_closed && !w->owner->withdrawing;
}
/* Snapshot inspected and handler returned. Newer epochs retain demand. */
static inline int dc9_wake_end(struct dc9_wake *w,unsigned long long run)
{
 if(!dc9_wake_valid(w) || !run || w->running!=run || w->owner->wake_run!=run)return 0;
 if(w->run_epoch>w->seen)w->seen=w->run_epoch;
 w->running=0;w->owner->wake_run=0;return 1;
}
static inline int dc9_wake_close(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w))return 0;
 if(!dc9_cont_cancel(w->owner,w->binding,w->continuation,0))return 0;
 w->closing=1;return dc9_wake_notify(w);
}
/* Positive cancellation/no-running evidence is required, not workqueue's
 * boolean result alone. Unknown disposition pins the whole record.
 */
static inline int dc9_wake_canceled(struct dc9_wake *w,unsigned long long delivery)
{
 if(!dc9_wake_valid(w) || !w->closing || w->publisher || w->running ||
    !delivery || w->queued!=delivery)return 0;
 w->queued=0;w->disabled=1;return 1;
}
/* Concrete recovery delivery after disabled queue quiescence. It must use
 * the continuation's existing unwind actor rather than mint callback authority.
 */
static inline unsigned long long dc9_wake_recover(struct dc9_wake *w)
{
 if(!dc9_wake_valid(w) || !w->closing || !w->disabled || w->publisher || w->queued ||
    w->running || w->owner->wake_run || w->owner->serial==~0ULL)return 0;
 w->run_epoch=w->epoch;w->running=++w->owner->serial;
 return w->owner->wake_run=w->running;
}
static inline int dc9_wake_drained(const struct dc9_wake *w)
{
 return w && w->self==w && w->owner && dc9_bound(w->owner,w->binding) &&
        !w->uncertain && (dc9_wake_valid(w) || (w->settled && !w->owner->wake_hold)) &&
        w->closing && !w->publisher && !w->queued &&
        !w->running && !w->owner->wake_run && w->epoch==w->seen;
}
/* Readiness admission must already be closed. This releases delivery only,
 * never PM/callback obligations. Final typed completion runs after release.
 */
static inline int dc9_wake_release(struct dc9_wake *w)
{
 if(!dc9_wake_drained(w))return 0;
 w->owner->wake_hold=0;w->settled=1;return 1;
}
#endif
