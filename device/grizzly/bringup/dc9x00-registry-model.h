/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_REGISTRY_MODEL_H
#define GRIZZLY_DC9X00_REGISTRY_MODEL_H
#include "dc9x00-continuation-model.h"
#include "dc9x00-wake-model.h"

struct dc9_registry_owner {
	unsigned long long id, binding;
	struct dc9_owner *owner;
	int snapshot, closed, drained;
};
struct dc9_registry_issuer { unsigned long long id, enrollment; };
enum dc9_registry_phase { DC9_REG_EMPTY, DC9_REG_OPEN, DC9_REG_CLOSING };
enum dc9_list_phase { DC9_LIST_NONE, DC9_LIST_VISIBLE, DC9_LIST_WITHDRAWN };
/* Core-owned storage, independent of the embedded kobject and driver.
 * The two pins may be returned in either order. The registry owns the
 * result until final consumption under namespace exclusion. */
struct dc9_cleanup {
	unsigned long long epoch, name;
	int typed, caller, producer, armed, freed;
};
struct dc9_registry {
	struct dc9_cleanup cleanup;
	struct dc9_registry *self;
	struct dc9_names *names;
	struct dc9_registration *registration;
	int cancel_requested, registered;
	struct dc9_unregister *removal;
	struct { unsigned long long id; int unbind; } manual[8];
	unsigned long long name_id;
	unsigned long long serial, epoch, driver, rollback_hold;
	enum dc9_registry_phase phase;
	enum dc9_list_phase list;
	unsigned long long readers[8];
	int uncertain;
	struct dc9_registry_owner owners[4];
	struct dc9_registry_issuer issuers[8];
};

/* Registry transitions use one admission lock. Enrollment owns device,
 * driver and module pins supplied by the adapter. The self address and
 * non-wrapping serial survive close and re-registration. */
static inline int dc9_registry_valid(const struct dc9_registry *r, unsigned long long epoch)
{
	return r->self==r && epoch && r->epoch==epoch;
}
static inline unsigned long long dc9_registry_open(struct dc9_registry *r, unsigned long long driver)
{
	if ((r->self && r->self!=r) || r->epoch || r->phase!=DC9_REG_EMPTY ||
	    r->uncertain || !driver || r->serial==~0ULL) return 0;
	r->self=r; r->driver=driver; r->phase=DC9_REG_OPEN;
	return r->epoch=++r->serial;
}
/* Keep two serials available for rollback and its drain worker. */
static inline int dc9_registry_room(const struct dc9_registry *r,unsigned count)
{
	return r->serial<=~0ULL-count-(r->registration ? 2ULL : 0ULL);
}
static inline int dc9_registry_accepts(const struct dc9_registry *r)
{
	return r->phase==DC9_REG_OPEN && !r->cancel_requested &&
	       (!r->registration || r->list==DC9_LIST_VISIBLE);
}
/* Explicit starts reserve before touching start->p under external lifetime
 * protection. Head walkers reserve under selection exclusion before borrowing
 * the node, even when no match callback will run. Zero forbids borrowing.
 */
static inline unsigned long long dc9_list_get(struct dc9_registry *r,
	unsigned long long epoch, int explicit_start)
{
	if(!dc9_registry_valid(r,epoch) || r->uncertain ||
	   r->list!=DC9_LIST_VISIBLE || !dc9_registry_room(r,1) ||
	   (explicit_start!=0 && explicit_start!=1) ||
	   (explicit_start && !dc9_registry_accepts(r)))return 0;
	for(int i=0;i<8;i++)
		if(!r->readers[i])return r->readers[i]=++r->serial;
	return 0;
}
/* After final cursor use or confirmed abandonment before acquisition. */
static inline int dc9_list_put(struct dc9_registry *r, unsigned long long epoch,
	unsigned long long ticket)
{
	if(!dc9_registry_valid(r,epoch) || r->uncertain || !ticket)return 0;
	for(int i=0;i<8;i++)if(r->readers[i]==ticket) {
		r->readers[i]=0;
		return 1;
	}
	return 0;
}
static inline int dc9_list_quiet(const struct dc9_registry *r)
{
	for(int i=0;i<8;i++)if(r->readers[i])return 0;
	return 1;
}
static inline struct dc9_registry_owner *dc9_registry_owner_find(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	if (dc9_registry_valid(r,epoch) && id)
		for (int i=0;i<4;i++) if(r->owners[i].id==id) return &r->owners[i];
	return 0;
}
static inline unsigned long long dc9_registry_owner_id(struct dc9_registry *r,
	unsigned long long epoch, const struct dc9_owner *o, unsigned long long b)
{
	if (dc9_registry_valid(r,epoch))
		for (int i=0;i<4;i++)
			if(r->owners[i].id && r->owners[i].owner==o && r->owners[i].binding==b)
				return r->owners[i].id;
	return 0;
}
/* Admit and enroll atomically BEFORE callbacks, PM or queue publication.
 * Returning zero forbids those effects. A driver-bound list is not used.
 * This bounded model enrolls one physical owner in one driver epoch. */
static inline unsigned long long dc9_registry_admit(struct dc9_registry *r,
	unsigned long long epoch, struct dc9_owner *o, unsigned long long b)
{
	struct dc9_registry_owner *slot=0;
	struct dc9_registry_issuer *issuer=0;
	if(!dc9_registry_valid(r,epoch) || r->uncertain || !dc9_registry_accepts(r) ||
	   !dc9_bound(o,b) || o->withdrawing || o->blocked || o->continuation_closed) return 0;
	for(int i=0;i<4;i++) if(r->owners[i].id && r->owners[i].owner==o) {
		if(r->owners[i].binding!=b || o->registry_hold!=r->owners[i].id) return 0;
		slot=&r->owners[i];
	}
	if(!slot && o->registry_hold) return 0;
	if(!slot) for(int i=0;i<4;i++) if(!r->owners[i].id){slot=&r->owners[i];break;}
	for(int i=0;i<8;i++) if(!r->issuers[i].id){issuer=&r->issuers[i];break;}
	if(!slot || !issuer || !dc9_registry_room(r,slot->id ? 1 : 2)) return 0;
	if(!slot->id){slot->id=++r->serial;slot->owner=o;slot->binding=b;o->registry_hold=slot->id;}
	issuer->enrollment=slot->id;
	return issuer->id=++r->serial;
}
static inline unsigned long long dc9_registry_cont_reserve(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long issuer, unsigned long long outer,
	unsigned long long callback, int counted)
{
	if(!dc9_registry_valid(r,epoch) || r->uncertain || !dc9_registry_accepts(r)) return 0;
	for(int i=0;i<8;i++) if(issuer && r->issuers[i].id==issuer) {
		struct dc9_registry_owner *s=dc9_registry_owner_find(r,epoch,r->issuers[i].enrollment);
		if(!s || !dc9_bound(s->owner,s->binding) || s->owner->registry_hold!=s->id) return 0;
		return dc9_cont_reserve(s->owner,s->binding,outer,callback,counted);
	}
	return 0;
}
/* Return ACK includes all publication results and forbids later publication. */
static inline int dc9_registry_issuer_done(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long issuer, int error)
{
	if(!dc9_registry_valid(r,epoch) || !issuer) return 0;
	for(int i=0;i<8;i++) if(r->issuers[i].id==issuer) {
		if(error){r->uncertain=1;return 0;}
		if(r->uncertain) return 0;
		r->issuers[i]=(struct dc9_registry_issuer){0};return 1;
	}
	return 0;
}
static inline int dc9_registry_close(struct dc9_registry *r, unsigned long long epoch)
{
	if(!dc9_registry_valid(r,epoch) || r->registration) return 0;
	r->phase=DC9_REG_CLOSING;return 1;
}
/* Snapshot under registry lock, then drop it before closing this owner.
 * Enrollment retains its object pin until registry retirement. */
static inline struct dc9_registry_owner *dc9_registry_snapshot(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	struct dc9_registry_owner *s=dc9_registry_owner_find(r,epoch,id);
	if(!s || r->phase!=DC9_REG_CLOSING || s->snapshot || s->closed ||
	   !dc9_bound(s->owner,s->binding)) return 0;
	s->snapshot=1;return s;
}
/* The sole snapshot borrower ACKs its final off-lock use after
 * dc9_cont_close. No further owner access through that snapshot is allowed. */
static inline int dc9_registry_owner_closed(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	struct dc9_registry_owner *s=dc9_registry_owner_find(r,epoch,id);
	if(!s || r->phase!=DC9_REG_CLOSING || !s->snapshot || s->closed ||
	   !dc9_bound(s->owner,s->binding) || !s->owner->continuation_closed) return 0;
	s->snapshot=0;s->closed=1;return 1;
}
/* Composition uses the caller's pinned delivery record. Snapshot and
 * final ACK are registry-locked transitions; owner close/notify between
 * them run outside that lock. Failed delivery closure retains the borrow.
 */
static inline int dc9_registry_close_owner_delivery(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id, struct dc9_wake *w)
{
	struct dc9_registry_owner *s=dc9_registry_owner_find(r,epoch,id);
	if(!s || !dc9_bound(s->owner,s->binding)) return 0;
	if(s->owner->wake_hold && (!w || !dc9_wake_valid(w) ||
	   w->owner!=s->owner || w->binding!=s->binding)) return 0;
	if(!dc9_registry_snapshot(r,epoch,id)) return 0;
	if(!dc9_cont_close(s->owner,s->binding)) return 0;
	if(s->owner->wake_hold && !dc9_wake_close(w)) return 0;
	return dc9_registry_owner_closed(r,epoch,id);
}
static inline int dc9_registry_owner_ack(struct dc9_registry *r,
	unsigned long long epoch, unsigned long long id)
{
	struct dc9_registry_owner *s=dc9_registry_owner_find(r,epoch,id);
	if(!s || r->phase!=DC9_REG_CLOSING || !s->closed || s->drained ||
	   !dc9_cont_drained(s->owner,s->binding)) return 0;
	s->drained=1;return 1;
}
static inline int dc9_registry_drained(const struct dc9_registry *r, unsigned long long epoch)
{
	if(!dc9_registry_valid(r,epoch) || r->uncertain || r->phase!=DC9_REG_CLOSING) return 0;
	for(int i=0;i<8;i++) if(r->issuers[i].id || r->manual[i].id) return 0;
	for(int i=0;i<4;i++) if(r->owners[i].id &&
	   (!r->owners[i].drained || r->owners[i].owner->registry_hold!=r->owners[i].id ||
	    !dc9_cont_drained(r->owners[i].owner,r->owners[i].binding))) return 0;
	return 1;
}
/* Releases modeled registry pins only. Physical shutdown has separate proof. */
static inline int dc9_registry_retire(struct dc9_registry *r, unsigned long long epoch)
{
	if(r->cleanup.caller || r->cleanup.producer || r->registration ||
	   r->registered || r->removal || r->name_id || r->rollback_hold || r->list!=DC9_LIST_NONE || !dc9_list_quiet(r) ||
	   !dc9_registry_drained(r,epoch)) return 0;
	for(int i=0;i<4;i++) {
		if(r->owners[i].id) r->owners[i].owner->registry_hold=0;
		r->owners[i]=(struct dc9_registry_owner){0};
	}
	r->cleanup=(struct dc9_cleanup){0};
	r->epoch=0;r->driver=0;r->phase=DC9_REG_EMPTY;return 1;
}
#endif
