export interface UserVO {
  id: string;
  email: string;
  nickname: string;
  roles: string[];
  createdAt: string;
}

export interface EmailCodeVO {
  email: string;
  expiresIn: number;
  cooldownSeconds: number;
  devCode?: string;
}

export interface TokenVO {
  accessToken: string;
  refreshToken: string;
  tokenType: "Bearer";
}

export interface LoginVO extends TokenVO {
  expiresIn: string;
  user: UserVO;
}
