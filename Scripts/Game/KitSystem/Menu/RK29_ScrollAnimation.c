//------------------------------------------------------------------------------------------------
//! Vanilla's horizontal scroller with a speed RK29_MarqueeOnHover can set; vanilla has no setter for it.
[BaseContainerProps()]
class RK29_ScrollAnimation : SCR_HorizontalScrollAnimationComponent
{
	//------------------------------------------------------------------------------------------------
	//! Safe while it animates: OnFrame reads the field every frame.
	void SetSpeedPxPerSec(float pxPerSec)
	{
		m_fAnimationSpeedPxPerSec = pxPerSec;
	}
}
